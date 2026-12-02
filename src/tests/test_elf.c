#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "headers/linker.h"
#include "headers/common.h"

void parse_elf(char *filename, elf_t *elf);

const char *EXECUTABLE_DIRECTORY = "./files/exe";

int main()
{
    elf_t src[2];
    char elf_fullpath[100];
    memset(elf_fullpath, 0, sizeof(elf_fullpath));
    sprintf(elf_fullpath, "%s/sum.elf.txt", EXECUTABLE_DIRECTORY);
    parse_elf(elf_fullpath, &src[0]);
    memset(elf_fullpath, 0, sizeof(elf_fullpath));
    sprintf(elf_fullpath, "%s/main.elf.txt", EXECUTABLE_DIRECTORY);
    parse_elf(elf_fullpath, &src[1]);
    // parse_elf("./files/exe/sum.elf.txt", &src[0]);
    // parse_elf("./files/exe/main.elf.txt", &src[1]);

    elf_t dst;
    elf_t *srcp[2];
    srcp[0] = &src[0];
    srcp[1] = &src[1];
    link_elf((elf_t **)&srcp, 2, &dst);

    char eof_fullpath[100];
    memset(eof_fullpath, 0, sizeof(eof_fullpath));
    sprintf(eof_fullpath, "%s/o.elf.txt", EXECUTABLE_DIRECTORY);
    write_eof(eof_fullpath, &dst);

    free_elf(&src[0]);
    free_elf(&src[1]);

    free_elf(&dst);

    return 0;
}