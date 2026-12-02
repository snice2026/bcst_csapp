
#ifndef __LINKER_H
#define __LINKER_H
#include <stdint.h>
#include "headers/algorithm.h"


#define MAX_CHAR_SECTION_NAME (32)
/*
    section header
    sh_name is the section name
    sh_addr is the start address of process
    sh_offset is the offset number of bytes from the header, but we define it with the count of lines from the header
    sh_size is the number of byte of one section, but we define it with the count of lines of the section
*/
typedef struct 
{
    char sh_name[MAX_CHAR_SECTION_NAME];
    uint64_t sh_addr;
    uint64_t sh_offset;     // line offset or effective line index
    uint64_t sh_size;
}sh_entry_t;

/*
func3 06 00 00 00 02 00  01 00   00 00 00 00 00 00 00 00 07 00 00 00 00 00 00 00 
      -----------        -----   ----------------------- -----------------------
        st_name   BT    st_shndx        st_value                st_size
data3 06 00 00 00 01 00  02 00   00 00 00 00 00 00 00 00 08 00 00 00 00 00 00 00 
      -----------        -----   ----------------------- -----------------------
        st_name   BT    st_shndx        st_value                st_size
和全局变量相比，静态变量data3与func3依然分别处在.data节与.text节，它们的大小与位置也分别由 Elf64_Sym.st_size和 Elf64_Sym.st_value给定。
Elf64_Sym.st_other是一直被置为0x00的。我们用以描述符号性质的，是8位的Elf64_Sym.st_info(即BT)。Elf64_Sym.st_info的8个bits被分为两个部分：
低4位(BT的低4位)的被解释为符号的类型(Type)，高4位(BT的高4位)为符号在源文件中的关联(Bind)，这里取值为0x1。Bind目前在Linux中有九种取值，我们主要关心前三种：
/usr/include/elf.h
1 #define   STB_LOCAL   0               //  Local symbol     
2 #define   STB_GOCAL   1               //  Glocal symbol   
3 #define   STB_WEAK    2               //  Weak  symbol
由于是静态符号，因此它们的Bind都是STB_LOCAL(0x0)。对比全局符号data1, data2,func1, func2, 它们的Bind全是 STB_GOCAL(0x01),
这是静态符号和全局符号的主要区别。而Type则依据它们是如何被定义的而设定，data*被定义为变量，因此Type为0x1, func*被定义为函数，
因此Type为0x2,具体参见下面几种情况。
1. #define   STT_NOTYPE 0
2. #define   STT_OBJECT 1
3. #define   STT_FUNC   2

Elf64_Sym.st_shndx(section header index) 2byte range: 0 ~ 2^16 
include 
        [0] 0x0000000000000000 Section All UNDEFINE content stored in this Section
        [1].text Section 
        [2].data Section 
        [..]
        [ ] Common Section
*/
typedef enum
{
    STB_LOCAL,
    STB_GLOBAL,
    STB_WEAK
} st_bind_t;

typedef enum
{
    STT_NOTYPE,
    STT_OBJECT,
    STT_FUNC
} st_type_t;

/*symbol table
st_name is symbol name(the string table index) in ELF, but in this struct is string such as the name of variable or function
bind is STB_* in ELF
type is STT_* in ELF
st_shndx is section header index in ELF, but in this struct we define it with char name, 
such as .text, .data, COMMON, SHN_UNDEF stored
st_value is offset in section or alignment in COMMOM section in ELF
st_size is the number of byte of one symbol in ELF, but in this struct we define it with count of lines of symbol if it's .text STT_FUNC
and with number of byte of symbol if it's COMMON STT_OBJECT
*/
typedef struct
{
    char st_name[MAX_CHAR_SECTION_NAME];
    st_bind_t bind;
    st_type_t type;
    char st_shndx[MAX_CHAR_SECTION_NAME];
    uint64_t st_value;      // in-section offset
    uint64_t st_size;       // count of lines of symbol
}st_entry_t;

typedef enum
{
    R_X86_64_32,
    R_X86_64_PC32,
    R_X86_64_PLT32,
} reltype_t;

/*
    typedef struct
    {
        Elf64_Addr			r_offset;	//Address
        Elf64_Xword			r_info;		//Relocation type and symbol index
        Elf64_Sxword	r_addend;		//Added
    }Elf64_Rela;

    uint64_t r_row;
    uint64_t r_col;
    替代 r_offset
    char buffer[MAX_ELF_FILE_LENGTH][MAX_ELF_FILE_WIDTH];
    SHT[.text].sh_offset + r_row + r_col
    for example, in main.elf.txt SHT[.text].sh_offset is in line "push   %rbp"
    4,7,R_X86_64_PC32,0,-4  // array, we don't know array's run-time addr
    5,7,R_X86_64_PLT32,3,-4 // sum
    row 4 is "mov    $0x2,%esi" 
    col 7 is "$"
    row 5 is "lea    0x0000000000000000(%rip),%rdi    // 14 <main+0x14>"
    col 7 is "0"
*/
typedef struct 
{
    uint64_t r_row;
    uint64_t r_col;
    reltype_t type;
    uint32_t sym;
    int64_t r_addend;
}rl_entry_t;


#define MAX_ELF_FILE_LENGTH (64)    // max 64 effective lines
#define MAX_ELF_FILE_WIDTH (128)    // max 128 chars per line

typedef struct
{
    char buffer[MAX_ELF_FILE_LENGTH][MAX_ELF_FILE_WIDTH];
    uint64_t line_count;

    uint64_t sht_count;
    sh_entry_t *sht;

    uint64_t symt_count;
    st_entry_t *symt;

    uint64_t reltext_count;
    rl_entry_t *reltext;

    uint64_t reldata_count;
    rl_entry_t *reldata;
} elf_t;

void parse_elf(char *filename, elf_t *elf);
void free_elf(elf_t *elf);
void link_elf(elf_t **srcs, int num_srcs, elf_t *dst);
void write_eof(const char *filename, elf_t *eof);

#endif
