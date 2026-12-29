#ifndef __UTIL_FILE_H__
#define __UTIL_FILE_H__

#include <stdio.h>

// caller is responsible for freeing result
char* file_read_string(FILE* file);

char* filename_find_ext(char* filename);

void filename_replace_ext(char* output, const char* input, const char* ext);

#endif