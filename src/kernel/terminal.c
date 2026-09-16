#include "terminal.h"

#include "kernel.h"
#include "memory.h"
#include "disk.h"
#include "keyboard.h"


const char* const art[] = {
    "          ^         ^      __   __    ____    ___      _____                 \n",
    "        /^~\\______/~^\\    |  \\_/  |  | ___|  /   \\    /     \\                \n",
    "       (   _      _   )   |  _ _  |  | |__  |  ^  |  |   \\___)~              \n",
    "      (    @^     @^   )  | | v | |  |  __| |  |  |   \\__   \\                \n",
    "      ( *      T       )  | |   | |  | |__  |  v  | _____\\   |               \n",
    "       (   =>  ^  <=  )   | |   | |  |____|  \\___/ /  __   * |               \n",
    "        \\        ____/-~________________~~~---=  \\__/   \\____/               \n",
    "        /    *               *               *    |                          \n",
    "   ____|    ____     *         ____               |                          \n",
    "  (_____   (____      ___     (__________________/             By Daniel     \n",
};


inode_t* cwd = 0;
char cwd_path[10][INODE_MAX_NAMESZ] = {0};
uint64_t cwd_path_level = 0;
uint64_t cwd_path_max = 10;


void setcwd_root(void)
{
    cwd = get_file(NULL, "");
    memset((void*)cwd_path, 0x00, sizeof(cwd_path));
    cwd_path_level = 0;

    strncpy(cwd_path[cwd_path_level++], "", INODE_MAX_NAMESZ);
}

void prompt(void)
{
    newline();
    set_text_colour(col_white);

    putc('@');
    for (uint64_t i = 0; i < cwd_path_level; i++)
        printf("%s/", cwd_path[i]);
    putc('>');
    putc(' ');

    while (1)
        putc(getchar());
}


void terminal_init(void)
{
    clear_screen();

    newline();
    set_text_colour(col_cyan);
    for (uint8_t i = 0; i < 10; i++)
        printf(art[i]);

    setcwd_root();
    prompt();
}