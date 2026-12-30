
Audio is converted using /opt/libdragon/bin/audioconv64

The default flags when converting audio is `--wav-compress 1 --wav-resample 22050 --wav-mono`

You can add a .txt next to any .wav file to override the flags

```
audioconv64 -- Audio conversion tool for libdragon

Usage:
   audioconv64 [flags] <file-or-dir> [[flags] <file-or-dir>..]

Supported conversions:
   * WAV/MP3 => WAV64 (Waveforms)
   * XM  => XM64  (MilkyTracker, OpenMPT)
   * YM  => YM64  (Arkos Tracker II)
   * SF2 => SF64  (SoundFont 2)
   * MID => MID64 (Standard MIDI File)

Global options:
   -o / --output <dir>          Specify output directory
   -v / --verbose               Verbose mode
   -d / --debug                 Dump uncompressed files in output directory for debugging
   -h / --help                  Show this help message
        --help-compress         Show detailed help for compression options

WAV/MP3 options:
   --wav-mono                   Force mono output
   --wav-resample <N>           Resample to a different sample rate
   --wav-compress <0|1|2|3>     Enable compression: 0=none, 1=vadpcm (default), 2=ulc, 3=opus
   --wav-loop <true|false>      Activate playback loop by default
   --wav-loop-offset <N>        Set looping offset (in samples; default: 0)
   --wav-seek <SEC|FILE>        Enable seeking support:
                                - if SEC is a float, add a seekpoint every SEC seconds
                                - if FILE, read a list of seekpoints (one per line):
                                  * integer sample offsets, or
                                  * timestamps in [hh:]mm:ss[.mmm] format

XM options:
   --xm-8bit                    Convert all samples to 8-bit
   --xm-ext-samples <dir>       Export samples externally as wav64 files in the specified directory
   --xm-compress <0|1>          Compression level for XM samples (default: 1=vadpcm)
   --xm-compress-data <0..3>    Compression level for XM binary data (default: 1)

YM options:
   --ym-compress <true|false>   Compress output file

SF2 options:
   --sf-compress <0|1>          Compression for SF samples (default: 1=vadpcm)

MID options:
   --mid-compress <0..3>        Asset compression level for MID64 (default: 1)
   ```