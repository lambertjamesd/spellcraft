# Keeping music out of the reverb

This describes a change that hasn't been made yet.

The reverb in `src/audio/reverb.c` runs on the output of the libdragon mixer. The mixer only has one output, so the
music gets reverb along with the sound effects. To keep the music dry, the mixer needs to write the music and the sound
effects to separate buffers. This can be done in a single mixer pass with a small patch to our libdragon fork.

```
channels 0-1  (music)         -> music_buffer ------------------+
                                                                v
channels 2-15 (sound effects) -> audio buffer -> reverb_process -> audio buffer
```

## How it works

The mixer works in rounds of up to 512 samples. For each round, `mixer_emit_round` queues these RSP commands

1. `MIX_CHANNEL` for every active channel, which adds the channel to an accumulator in DMEM
2. `MIX_FLUSH`, which copies the accumulator to RDRAM, clears it and publishes the id of the finished round

`MIX_FLUSH` clears the accumulator, so a second flush partway through the channels gives a second output. The channels
queued before it go to one buffer and the channels after it go to the other. Every channel is still only mixed once and
the RSP microcode doesn't need to change.

### Things to be careful of

- **The first flush must publish the previous round id.** The CPU uses the id to know when it can overwrite the input
  of a round. The sound effect channels haven't been read at the first flush, so publishing the current id there could
  corrupt them.
- **The first `MIX_CHANNEL` after each flush should set `CH_FLAGS_CLEAR_ACCUM`**, the same as at the start of a round.
- **The split can be reached without any channels playing.** Both buffers still need to be written, otherwise they
  repeat old audio. `Mixer.hi_ch` can also be lower than the split channel, so the split is checked after the loop too.
- **A stereo waveform uses two channels.** The split can't be between them.

## Step 1: Patch libdragon

This adds `mixer_poll_split`. The existing `mixer_poll`, `mixer_poll_async` and `mixer_try_play` behave as before.

Save this as `split.patch` and run `git apply split.patch` in the `libdragon` folder.

```diff
--- a/include/mixer.h
+++ b/include/mixer.h
@@ -636,6 +636,21 @@
  * @param[in]   nsamples        Number of stereo samples to generate.
  */
 void mixer_poll(int16_t *out, int nsamples);
+
+/**
+ * @brief Run the mixer, writing the first channels to a separate buffer.
+ *
+ * Same as #mixer_poll, but channels below split_ch are mixed into split_out
+ * and the others into out. Both buffers must be 8-byte aligned, uncached and
+ * hold nsamples stereo samples.
+ *
+ * @param[in]   out             Output for channels split_ch and above.
+ * @param[in]   split_out       Output for channels below split_ch.
+ * @param[in]   split_ch        First channel written to out. This can't be
+ *                              the second half of a stereo channel.
+ * @param[in]   nsamples        Number of stereo samples to generate.
+ */
+void mixer_poll_split(int16_t *out, int16_t *split_out, int split_ch, int nsamples);
 
 /**
  * @brief Request the mixer to try and write audio samples to be played,
--- a/src/audio/mixer.c
+++ b/src/audio/mixer.c
@@ -2206,12 +2206,28 @@
 		samplebuffer_dma_wait(&Mixer.ch_buf[bufch]);
 }
 
+// Write the accumulator out to @p out and publish @p done_id. Every input window
+// of round @p done_id must have been read by the commands queued so far.
+static void mixer_emit_flush(int32_t *out, int ns, uint32_t done_id, bool clear_accum) {
+	// All channels were silent: the accumulator must still be cleared before
+	// being flushed out.
+	if (clear_accum)
+		mixer_emit_channel(0, CH_FLAGS_CLEAR_ACCUM, (mixer_round_vol_t){0}, 0, 0, 0, 0, NULL, ns);
+
+	rspq_write(__mixer_overlay_id, MIXER_CMD_FLUSH,
+		(uint32_t)ns, PhysicalAddr(out), done_id,
+		PhysicalAddr((void*)Mixer.round_done));
+}
+
 // Emit one mix round: a MIX_CHANNEL per active channel, plus the flush that
 // writes the accumulator out to @p out.
 //
 // Phase A kicks all streamed fetches so PI DMAs pipeline across channels;
 // Phase B waits for each channel's DMA only when about to emit its command.
-static void mixer_emit_round(int32_t *out, int ns, mixer_fx16_t gvol, int64_t tick) {
+//
+// If @p split_out is not NULL, channels below @p split_ch are written there
+// instead of @p out.
+static void mixer_emit_round(int32_t *out, int32_t *split_out, int split_ch, int ns, mixer_fx16_t gvol, int64_t tick) {
 	bool clear_accum = true;
 
 	// The windows fetched below belong to this round, and stay live until the
@@ -2245,6 +2261,14 @@
 	// Phase B: emit, syncing each channel's DMA at the last moment.
 	PROFILE_SCOPE(PS_MIXER_CMD) {
 	for (int ch = 0; ch < Mixer.hi_ch; ch++) {
+		if (split_out && ch == split_ch) {
+			// The rest of this round has yet to read its input, so only the
+			// previous round can be reported as done.
+			mixer_emit_flush(split_out, ns, round_id - 1, clear_accum);
+			split_out = NULL;
+			clear_accum = true;
+		}
+
 		mixer_channel_t *c = &Mixer.channels[ch];
 		mixer_channel_t *owner = (c->flags & CH_FLAGS_STEREO_SUB) ? c-1 : c;
 		uint32_t flags = c->flags & (CH_FLAGS_BPS_SHIFT | CH_FLAGS_16BIT |
@@ -2338,14 +2362,13 @@
 	}
 
 	PROFILE_START(PS_MIXER_RSPQ, 1);
-	// All channels were silent: the accumulator must still be cleared before
-	// being flushed out.
-	if (clear_accum)
-		mixer_emit_channel(0, CH_FLAGS_CLEAR_ACCUM, (mixer_round_vol_t){0}, 0, 0, 0, 0, NULL, ns);
-
-	rspq_write(__mixer_overlay_id, MIXER_CMD_FLUSH,
-		(uint32_t)ns, PhysicalAddr(out), round_id,
-		PhysicalAddr((void*)Mixer.round_done));
+	// No channel at or above split_ch has ever played
+	if (split_out) {
+		mixer_emit_flush(split_out, ns, round_id - 1, clear_accum);
+		clear_accum = true;
+	}
+
+	mixer_emit_flush(out, ns, round_id, clear_accum);
 	PROFILE_STOP(PS_MIXER_RSPQ, 1);
 	}
 }
@@ -2376,7 +2399,7 @@
 
 static void mixer_invoke_soft(int round_ns);
 
-static void mixer_exec(int32_t *out, int num_samples) {
+static void mixer_exec(int32_t *out, int32_t *split_out, int split_ch, int num_samples) {
 	PROFILE_SCOPE(PS_MIXER_EXEC) {
 	tracef("mixer_exec: 0x%x samples\n", num_samples);
 
@@ -2391,7 +2414,7 @@
 			ns = mixer_round_length(num_samples - offset);
 		}
 		PROFILE_SCOPE(PS_MIXER_EMIT) {
-			mixer_emit_round(out + offset, ns, gvol, Mixer.ticks);
+			mixer_emit_round(out + offset, split_out ? split_out + offset : NULL, split_ch, ns, gvol, Mixer.ticks);
 		}
 		PROFILE_SCOPE(PS_MIXER_ADVANCE) {
 			mixer_advance(ns);
@@ -2479,9 +2502,9 @@
 	Mixer.throttled = false;
 }
 
-/** @brief Poll the mixer asynchronously. */
-void mixer_poll_async(int16_t *out16, int num_samples) {
+static void mixer_poll_split_async(int16_t *out16, int16_t *split_out16, int split_ch, int num_samples) {
 	int32_t *out = (int32_t*)out16;
+	int32_t *split_out = (int32_t*)split_out16;
 
 	// Since the AI can only play an even number of samples,
 	// it's not possible to call this function with an odd number,
@@ -2495,6 +2518,8 @@
 	// #mixer_round_length guarantee.
 	assertf(((uint32_t)out16 & 7) == 0,
 		"mixer output buffer must be 8-byte aligned: %p", out16);
+	assertf(((uint32_t)split_out16 & 7) == 0,
+		"mixer split buffer must be 8-byte aligned: %p", split_out16);
 
 	// Sample buffers span #MIXER_POLL_LOOKAHEAD polls. Wait for the oldest
 	// still-live one before starting, so a refill cannot overwrite windows
@@ -2515,6 +2540,8 @@
 		num_samples = (int)MIN(num_samples, Mixer.max_samples+extra) & ~1;
 		Mixer.max_samples -= num_samples;
 		memset(out + num_samples, 0, (total - num_samples) * sizeof(int32_t));
+		if (split_out)
+			memset(split_out + num_samples, 0, (total - num_samples) * sizeof(int32_t));
 	}
 
 	while (num_samples > 0) {
@@ -2529,8 +2556,10 @@
 			ns = delay > 0 ? MIN(ns, (int)ROUND_UP(delay, 2)) : 0;
 		}
 		if (ns > 0) {
-			mixer_exec(out, ns);
+			mixer_exec(out, split_out, split_ch, ns);
 			out += ns;
+			if (split_out)
+				split_out += ns;
 			num_samples -= ns;
 		}
 		if (e && Mixer.ticks >= e->ticks) {
@@ -2549,23 +2578,38 @@
 	Mixer.poll_count++;
 }
 
-void mixer_poll(int16_t *out16, int num_samples) {
+/** @brief Poll the mixer asynchronously. */
+void mixer_poll_async(int16_t *out16, int num_samples) {
+	mixer_poll_split_async(out16, NULL, 0, num_samples);
+}
+
+void mixer_poll_split(int16_t *out16, int16_t *split_out16, int split_ch, int num_samples) {
+	assertf(split_ch >= 0 && split_ch <= Mixer.num_channels, "invalid split channel %d", split_ch);
+	assertf(split_ch == Mixer.num_channels || !(Mixer.channels[split_ch].flags & CH_FLAGS_STEREO_SUB),
+		"channel %d is the second half of a stereo channel", split_ch);
+
 	// Sample buffers only span what a poll can queue (see
 	// #__mixer_inflight_samples), so a caller asking for more than that in one
 	// go would wrap onto windows still live from earlier in the same call.
 	// Sync along the way instead, which costs nothing for the usual sizes.
 	int budget = __mixer_inflight_samples() & ~1;
 	while (num_samples > budget) {
-		mixer_poll_async(out16, budget);
+		mixer_poll_split_async(out16, split_out16, split_ch, budget);
 		rspq_highpri_sync();
 		out16 += budget * 2;
+		if (split_out16)
+			split_out16 += budget * 2;
 		num_samples -= budget;
 	}
-	mixer_poll_async(out16, num_samples);
+	mixer_poll_split_async(out16, split_out16, split_ch, num_samples);
 	// Preserve the synchronous contract for direct callers (user-owned
 	// buffer / legacy audio_set_buffer_callback). One sync per poll instead
 	// of one per mixer_exec.
 	rspq_highpri_sync();
+}
+
+void mixer_poll(int16_t *out16, int num_samples) {
+	mixer_poll_split(out16, NULL, 0, num_samples);
 }
 
 void mixer_try_play(void)
```

## Step 2: Update the game

`reverb_process` gets a `dry` buffer that is added in after the reverb. Doing it in the same loop means the audio buffer,
which is uncached, is only read and written once.

Run `git apply` in the root of the project for this one.

```diff
--- a/src/audio/audio.c
+++ b/src/audio/audio.c
@@ -6,6 +6,8 @@
 #include "../time/time.h"
 
 #define MAX_ACTIVE_SOUNDS       16
+// channel 0 plays music and channel 1 is reserved
+#define MUSIC_CHANNELS          2
 #define SPEED_OF_SOUND          343
 #define OUTPUT_SAMPLE_RATE      44100
 
@@ -45,6 +47,8 @@
 };
 
 static wav64_t* target_music = NULL;
+// the music without any sound effects, only used while the reverb is on
+static short* music_buffer;
 
 static const reverb_params_t default_reverb = {
     .decay_time = 4.0f,
@@ -81,6 +85,8 @@
 void audio_player_init() {
     audio_init(OUTPUT_SAMPLE_RATE, TOTAL_AUDIO_BUFFERS);
     mixer_init(MAX_ACTIVE_SOUNDS);
+    // mixer_init changes the buffer length so this has to come after it
+    music_buffer = malloc_uncached(audio_get_buffer_length() * 2 * sizeof(short));
     reverb_init(audio_get_frequency(), &default_reverb);
 
     for (int i = 0; i < MAX_ACTIVE_SOUNDS; i += 1) {
@@ -280,8 +286,8 @@
     while (audio_can_write()) {
         short* buffer = audio_write_begin();
         int length = audio_get_buffer_length();
-        mixer_poll(buffer, length);
-        reverb_process(buffer, length);
+        mixer_poll_split(buffer, music_buffer, MUSIC_CHANNELS, length);
+        reverb_process(buffer, music_buffer, length);
         audio_write_end();
     }
 }
--- a/src/audio/reverb.c
+++ b/src/audio/reverb.c
@@ -187,13 +187,14 @@
     return reverb.wet != 0;
 }
 
-void reverb_process(int16_t* buffer, int sample_count) {
+void reverb_process(int16_t* buffer, const int16_t* dry, int sample_count) {
     if (!reverb.wet) {
         return;
     }
 
     uint64_t* curr = (uint64_t*)buffer;
     uint64_t* end = curr + (sample_count >> 1);
+    const uint64_t* curr_dry = (const uint64_t*)dry;
 
     int32_t damping = reverb.damping;
     int32_t wet = reverb.wet;
@@ -224,11 +225,18 @@
         left = q15_mul(left, wet);
         right = q15_mul(right, wet);
 
+        union sample_pair dry_pair = {0};
+
+        if (curr_dry) {
+            dry_pair.all = *curr_dry;
+            curr_dry += 1;
+        }
+
         // interpolate back to the full sample rate
-        pair.channels[0] = clamp_sample(pair.channels[0] + ((prev_l + left) >> 1));
-        pair.channels[1] = clamp_sample(pair.channels[1] + ((prev_r + right) >> 1));
-        pair.channels[2] = clamp_sample(pair.channels[2] + left);
-        pair.channels[3] = clamp_sample(pair.channels[3] + right);
+        pair.channels[0] = clamp_sample(pair.channels[0] + dry_pair.channels[0] + ((prev_l + left) >> 1));
+        pair.channels[1] = clamp_sample(pair.channels[1] + dry_pair.channels[1] + ((prev_r + right) >> 1));
+        pair.channels[2] = clamp_sample(pair.channels[2] + dry_pair.channels[2] + left);
+        pair.channels[3] = clamp_sample(pair.channels[3] + dry_pair.channels[3] + right);
 
         prev_l = left;
         prev_r = right;
--- a/src/audio/reverb.h
+++ b/src/audio/reverb.h
@@ -23,6 +23,7 @@
 bool reverb_is_active();
 // Adds reverb to interleaved 16 bit stereo samples in place.
 // buffer must be 8 byte aligned and sample_count must be even
-void reverb_process(int16_t* buffer, int sample_count);
+// dry is added to the result without going through the reverb and can be NULL
+void reverb_process(int16_t* buffer, const int16_t* dry, int sample_count);
 
 #endif
--- a/tools/reverb/player.c
+++ b/tools/reverb/player.c
@@ -93,7 +93,7 @@
         }
 
         player_fill(block);
-        reverb_process(block, BLOCK_SIZE);
+        reverb_process(block, NULL, BLOCK_SIZE);
 
         bool is_finished = player.position >= player.sound.sample_count && !player.loop;
         player.silent_blocks = is_finished && is_silent(block) ? player.silent_blocks + 1 : 0;
```

When the reverb is off, `audio_player_mix` uses `mixer_try_play`, which mixes everything into one buffer. `music_buffer`
isn't used in that case. This matters because `reverb_process` returns early when `wet` is 0 and wouldn't add the music.

## Step 3: Install libdragon

The game builds against `/opt/libdragon`, not the submodule, so the patched version has to be installed. Do this before
building the game or it will fail because `mixer_poll_split` is missing.

```
cd libdragon
git status    # anything uncommitted gets installed too
make
sudo make install N64_INST=/opt/libdragon
```

The submodule may have moved on since the installed version was built. If so, rebuild tiny3d and do a `make clean-src`
in this project as well.

Then

1. Commit the patch to the libdragon fork, push it and update the submodule in this project
2. Run `./docker_build` so the docker image has it. This also pushes the image

## Step 4: Test it

- With `wet` at 1 and a long `decay_time`, music on its own should sound the same as it does with `wet` at 0
- Sound effects should still have reverb while music is playing
- Stop the music. There should be silence and not a repeating buzz, which would mean `music_buffer` isn't being cleared
- Let a scene run for a few minutes with a lot of sound effects. Clicks or garbled sounds that weren't there before
  point to the round id being wrong
- Run a debug build of libdragon to get the asserts for the split channel and the buffer alignment

## Cost

| | |
|---|---|
| RSP | One more DMA of up to 2 KB and an accumulator clear per round |
| CPU | One uncached 64 bit read and four adds for every two stereo samples |
| Memory | 4 KB for `music_buffer`, which is 1024 stereo samples |

## Status of the patch

The patches compile with the N64 toolchain. Adding the dry buffer was checked on a PC and doesn't change the reverb. The
split hasn't been linked into a ROM or run on hardware or an emulator.

## Alternatives

- **Call `mixer_poll` twice**, with the music channels frozen for one call and the sound effects frozen for the other.
  This doesn't need a libdragon patch, but frozen channels are still processed so the RSP work about doubles. The
  mixer's clock also runs twice as fast, which breaks volume ramps.
- **Make the mixer support multiple instances.** All of its state is in a static struct and the RSP keeps a table of
  pointers per channel, so this is a much bigger change for the same result.
