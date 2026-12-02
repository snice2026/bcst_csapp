

#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "headers/linker.h"
#include "headers/common.h"

hashtable_t *link_constant_dict;

#ifdef DEBUG_LINK
static void print_sh_entry(sh_entry_t *sh)
{
    printf("%s\t%llx\t%llu\t%llu\n",
        sh->sh_name,
        sh->sh_addr,
        sh->sh_offset,
        sh->sh_size);
}

static void print_symtab_entry(st_entry_t *ste)
{
    printf("%s\t%d\t%d\t%s\t%llu\t%llu\n",
        ste->st_name,
        ste->bind,
        ste->type,
        ste->st_shndx,
        ste->st_value,
        ste->st_size);
}

static void print_relocation_entry(rl_entry_t *rte)
{
    printf("%llu\t%llu\t%d\t%u\t%lld\n",
        rte->r_row,
        rte->r_col,
        rte->type,
        rte->sym,
        rte->r_addend);
}

#endif

/*

        ent ***
           |
           |
           |
           |-> arr**|-----------|
                    |   arr[0]  |-------------->       * col0[........]
                    |-----------|
                    |   arr[1]  |-------------->         col1[........]
                    |-----------|
                    |   ...     |
                    |-----------|

*/
static int parse_table_entry(char *str, char ***ent)
{
    //column 0, column 1, column 2, column 3
    //parse line as table entries
    int count_col = 1;
    int len = strlen(str);
    
    for(int i = 0; i < len; ++i)
    {
        if(',' == str[i])
        {
            count_col++;
        }
    }

    char **arr = malloc(count_col * sizeof(char*));
     if(!arr)
    {
        printf("arr malloc failed");
        return -1;
    }
    *ent = arr;

    int col_index = 0;
    int col_width = 0;
    char col_buf[32];
    for(int i= 0; i < len+1; ++i)
    {
        if(',' == str[i] || '\0' == str[i])
        {
            assert(col_index < count_col);
            
            //malloc and copy
            char *col = malloc((col_width + 1) * sizeof(char));
            if(!col)
            {
                printf("col malloc failed");
                return -1;
            }
            for(int j = 0; j < col_width; ++j)
            {
                col[j] = col_buf[j];
            }
            col[col_width] = '\0';            

            //update 
            col_width = 0;
            arr[col_index] = col;
            col_index++;
            
        }
        else
        {
            assert(col_width < 32);
            col_buf[col_width] = str[i];
            col_width++;
        }
    }

    // for(int i = 0; i < count_col; ++i)
    // {
    //     printf("%s %s\n", __FUNCTION__, arr[i]);
    // }
    return count_col;
}

static void free_table_entry(char **ent, int n)
{
    for(int i = 0; i < n; ++i)
    {
        free(ent[i]);
    }
    free(ent);
}

/*
    深入理解计算机系统14 链接--解析节头表符号表
*/
//section header
static void parse_sh(char *str, sh_entry_t *sh)
{
    // .text,0x0,4,22
    char **cols;
    int num_cols = parse_table_entry(str, &cols);
    assert(num_cols == 4);


    strcpy(sh->sh_name, cols[0]);
    sh->sh_addr = string2uint(cols[1]);
    sh->sh_offset = string2uint(cols[2]);
    sh->sh_size = string2uint(cols[3]);

    free_table_entry(cols, num_cols);
}

static void parse_symtab(char *str, st_entry_t *ste)
{
    // sum,STB_GLOBAL,STT_FUNCTION,.text,0,22
    char **cols;
    int num_cols = parse_table_entry(str, &cols);
    assert(num_cols == 6);

    assert(ste != NULL);
    strcpy(ste->st_name, cols[0]);

    // select symbol bind
    uint64_t bind_value;
    if(hashtable_get(link_constant_dict, cols[1], &bind_value) == 0)
    {
        //failed
        printf("symbol bind is neiter LOCAL, GLOBAL, nor WEAK\n");
        exit(0);
    }
    ste->bind = bind_value;

    // select symbol type
    uint64_t type_value;
    if(hashtable_get(link_constant_dict, cols[2], &type_value) == 0)
    {
        //failed
        printf("symbol type is neiter NOTYPE, OBJECT, nor FUNC\n");
        exit(0);
    }
    ste->type = type_value;

    strcpy(ste->st_shndx, cols[3]);

    ste->st_value = string2uint(cols[4]);
    ste->st_size = string2uint(cols[5]);

    free_table_entry(cols, num_cols);
}

/*
    深入理解计算机系统17 链接--引用重定位
*/
static void parse_relocation(char *str, rl_entry_t *rte)
{
    // 4,7,R_X86_64_PC32,0,-4
    char **cols;
    int num_cols = parse_table_entry(str, &cols);
    assert(num_cols == 5);

    assert(rte != NULL);
    rte->r_row = string2uint(cols[0]);
    rte->r_col = string2uint(cols[1]);

    // select relocation type
    uint64_t type_value;
    if(hashtable_get(link_constant_dict, cols[2], &type_value) == 0)
    {
        // failed
        printf("relocation type is neiter R_X86_64_32, R_X86_64_PC32, nor R_X86_64_PLT32\n");
        exit(0);
    }
    rte->type = (st_type_t)type_value;

    rte->sym = string2uint(cols[3]);

    uint64_t bitmap = string2uint(cols[4]);
    rte->r_addend = *(int64_t *)&bitmap;

    free_table_entry(cols, num_cols);
}

/*
    深入理解计算机系统13 链接-读取ELF文本
*/
static int read_elf(const char *filename, uint64_t bufaddr)
{
    // open file and read
    FILE *fp;
    fp = fopen(filename, "r");
    if (fp == NULL)
    {
#ifdef DEBUG_LINK
        printf("unable to open file %s\n", filename);
#endif
        exit(1);
    }

    // read text file line by line
    char line[MAX_ELF_FILE_WIDTH];
    int line_counter = 0;

    while(fgets(line, MAX_ELF_FILE_WIDTH, fp) != NULL)
    {
        int len = strlen(line);
        
        if((0 == len) || 
            (len >= 1 && (line[0] == '\n' || line[0] == '\r')) ||
            (len >= 2 && ('/' == line[0] && '/' == line[1])))
        {
            continue;
        }
        
        // check if is empty or white line
        int iswhite = 1;
        for (int i = 0; i < len; ++ i)
        {
            iswhite = iswhite && ((' ' == line[i]) || ('\t' == line[i]) || ('\r' == line[i]));
        }
        if (iswhite == 1)
        {
            continue;
        }

        // to this line, this line is not white and contains information
        if(line_counter < MAX_ELF_FILE_LENGTH)
        {
            uint64_t addr = bufaddr + line_counter * MAX_ELF_FILE_WIDTH * sizeof(char);
            char *linebuf = (char*)(uintptr_t)addr;
            int i = 0;
            while(i < len && i < MAX_ELF_FILE_WIDTH)
            {
                if((line[i] == '\n') || 
                    (line[i] == '\r') || 
                    ((i + 1 < len) && (i + 1 < MAX_ELF_FILE_WIDTH) && (line[i] == '/' && line[i + 1] == '/')))
                {
                    break;
                }
                linebuf[i] = line[i];
                i++;
            }
            linebuf[i] = '\0';
            line_counter++;
        }
        else
        {
#ifdef DEBUG_LINK
            printf("elf file %s is too long (>%d)\n", filename, MAX_ELF_FILE_LENGTH);
#endif
            fclose(fp);
            exit(1);
        }
    }

    fclose(fp);
    assert(string2uint((const char*)(uintptr_t)bufaddr) == line_counter);
    return line_counter++;
}

static void init_dictionary()
{
    if (link_constant_dict != NULL)
    {
        return;
    }

    link_constant_dict = hashtable_construct(4);

    link_constant_dict = hashtable_insert(link_constant_dict, "STB_LOCAL", STB_LOCAL);
    link_constant_dict = hashtable_insert(link_constant_dict, "STB_GLOBAL", STB_GLOBAL);
    link_constant_dict = hashtable_insert(link_constant_dict, "STB_WEAK", STB_WEAK);

    link_constant_dict = hashtable_insert(link_constant_dict, "STT_NOTYPE", STT_NOTYPE);
    link_constant_dict = hashtable_insert(link_constant_dict, "STT_OBJECT", STT_OBJECT);
    link_constant_dict = hashtable_insert(link_constant_dict, "STT_FUNC", STT_FUNC);

    link_constant_dict = hashtable_insert(link_constant_dict, "R_X86_64_32", R_X86_64_32);
    link_constant_dict = hashtable_insert(link_constant_dict, "R_X86_64_PC32", R_X86_64_PC32);
    link_constant_dict = hashtable_insert(link_constant_dict, "R_X86_64_PLT32", R_X86_64_PLT32);
}

void parse_elf(char *filename, elf_t *elf)
{
    assert(elf != NULL);
    elf->line_count = read_elf(filename, (uint64_t)(uintptr_t)(&(elf->buffer)));

    if(0 == elf->line_count)
    {
        printf("elf->line_count: %lld\n", elf->line_count);
        return;
    }

    for (int i = 0; i < elf->line_count; ++ i)
    {
        printf("[%d]\t%s\n", i, elf->buffer[i]);
    }

    init_dictionary();

    // parse section headers
    elf->sht_count = string2uint(elf->buffer[1]);
    elf->sht = malloc(elf->sht_count * sizeof(sh_entry_t));
    if(!elf->sht)
    {
        printf("elf->sht malloc failed\n");
        return;
    }
    memset(elf->sht, 0, elf->sht_count * sizeof(sh_entry_t));

    sh_entry_t *symt_sh = NULL;
    sh_entry_t *rtext_sh = NULL;
    sh_entry_t *rdata_sh = NULL;

    for (int i = 0; i < elf->sht_count; ++ i)
    {
        parse_sh(elf->buffer[2+i], &(elf->sht[i]));
#ifdef DEBUG_LINK
        print_sh_entry(&(elf->sht[i]));
#endif        
        if (strcmp(elf->sht[i].sh_name, ".symtab") == 0)
        {
            // this is the section header for symbol table
            symt_sh = &(elf->sht[i]);
        }
        else if (strcmp(elf->sht[i].sh_name, ".rel.text") == 0)
        {
            // this is the section header for .rel.text
            rtext_sh = &(elf->sht[i]);
        }
        else if (strcmp(elf->sht[i].sh_name, ".rel.data") == 0)
        {
            // this is the section header for .rel.dat
            rdata_sh = &(elf->sht[i]);
        }
    }

    if(!symt_sh)
    {
        printf("symt_sh is NULL\n");
        return;
    }

    assert(symt_sh != NULL);    

    // parse symbol table
    elf->symt_count = symt_sh->sh_size;
    elf->symt = malloc(elf->symt_count * sizeof(st_entry_t));
    if(!elf->symt)
    {
        printf("elf->symt malloc failed\n");
        return;
    }
    memset(elf->symt, 0, elf->symt_count * sizeof(st_entry_t));
    for (int i = 0; i < symt_sh->sh_size; ++ i)
    {
        parse_symtab(elf->buffer[i + symt_sh->sh_offset], &elf->symt[i]);
#ifdef DEBUG_LINK
        print_symtab_entry(&(elf->symt[i]));
#endif        
    }

    // parse relocation table
    if(rtext_sh)
    {
        elf->reltext_count = rtext_sh->sh_size;
        elf->reltext = malloc(elf->reltext_count * sizeof(st_entry_t));
        if(!elf->reltext)
        {
            printf("elf->reltext malloc failed\n");
            return;
        }
        memset(elf->reltext, 0, elf->reltext_count * sizeof(st_entry_t));
        for(int i = 0; i < rtext_sh->sh_size; ++i)
        {
            parse_relocation(elf->buffer[i + rtext_sh->sh_offset], &elf->reltext[i]);
#ifdef DEBUG_LINK
        print_relocation_entry(&(elf->reltext[i]));
#endif            
        }
        
    }
    else
    {
        
        elf->reltext = NULL;
        elf->reltext_count = 0;
    }
    
    if(rdata_sh)
    {
        elf->reldata_count = rdata_sh->sh_size;
        elf->reldata = malloc(elf->reldata_count * sizeof(st_entry_t));
        if(!elf->reldata)
        {
            printf("elf->reldata malloc failed\n");
            return;
        }
        memset(elf->reldata, 0, elf->reldata_count * sizeof(st_entry_t));
        for(int i = 0; i < rdata_sh->sh_size; ++i)
        {
            parse_relocation(elf->buffer[i + rdata_sh->sh_offset], &elf->reldata[i]);
#ifdef DEBUG_LINK
        print_relocation_entry(&(elf->reldata[i]));
#endif            
        }
    }
    else
    {
        elf->reldata = NULL;
        elf->reldata_count = 0;
        
    }
}

void write_eof(const char *filename, elf_t *eof)
{
    FILE *fp = fopen(filename, "w");
    if (fp == NULL)
    {
#ifdef DEBUG_LINK
        printf("unable to open file %s\n", filename);
#endif 
        exit(1);
    }

    for(int i = 0; i < eof->line_count; ++i)
    {
        fprintf(fp, "%s\n", eof->buffer[i]);
    }

    fclose(fp);

    // free hash table
    hashtable_free(link_constant_dict);
}

void free_elf(elf_t *elf)
{
    if(elf->sht)
    {
        
        free(elf->sht);
    }

    if(elf->symt)
    {
        
        free(elf->symt);
    }
    if(elf->reltext)
    {
        
        free(elf->reltext);
    }
    if(elf->reldata)
    {
        
        free(elf->reldata);
    }
}
