#include "file.h"

#include "../test/framework_test.h"

#include <string.h>

static void test_replace_ext(struct test_context* t, const char* input, const char* ext, const char* expected) {
    char output[64];
    // make sure the result is terminated by the function, not by leftover zeros
    memset(output, 'x', sizeof(output));
    filename_replace_ext(output, input, ext);
    test_str_equal(t, expected, output);
}

void test_filename_replace_ext(struct test_context* t) {
    // same length, shorter, longer and removed
    test_replace_ext(t, "rom:/meshes/apprentice.tmesh", ".sanim", "rom:/meshes/apprentice.sanim");
    test_replace_ext(t, "rom:/meshes/apprentice.tmesh", ".mat", "rom:/meshes/apprentice.mat");
    test_replace_ext(t, "a.c", ".tmesh", "a.tmesh");
    test_replace_ext(t, "rom:/meshes/apprentice.tmesh", "", "rom:/meshes/apprentice");

    // only the last extension is replaced
    test_replace_ext(t, "mesh.old.tmesh", ".anim", "mesh.old.anim");
    test_replace_ext(t, "mesh.", ".anim", "mesh.anim");

    // the extension is added if there isn't one
    test_replace_ext(t, "rom:/meshes/apprentice", ".anim", "rom:/meshes/apprentice.anim");

    // a dot in a folder name is not an extension
    test_replace_ext(t, "rom:/meshes.v2/apprentice", ".anim", "rom:/meshes.v2/apprentice.anim");
    test_replace_ext(t, "rom:/meshes.v2/apprentice.tmesh", ".anim", "rom:/meshes.v2/apprentice.anim");
}

void test_filename_replace_ext_keeps_input(struct test_context* t) {
    char input[] = "rom:/meshes/apprentice.tmesh";
    char output[64];
    filename_replace_ext(output, input, ".anim");
    test_str_equal(t, "rom:/meshes/apprentice.tmesh", input);
    test_str_equal(t, "rom:/meshes/apprentice.anim", output);
}

// with no '.' or '/' in the name the search reaches the start of the string,
// it must not look at the memory before it
void test_filename_replace_ext_bounds(struct test_context* t) {
    char buffer[64];
    memset(buffer, '.', sizeof(buffer));
    char* output = &buffer[8];

    filename_replace_ext(output, "apprentice", ".anim");
    test_str_equal(t, "apprentice.anim", output);
    test_eqi(t, '.', buffer[7]);

    memset(buffer, '.', sizeof(buffer));
    filename_replace_ext(output, "", ".anim");
    test_str_equal(t, ".anim", output);
    test_eqi(t, '.', buffer[7]);
}
