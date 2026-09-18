#include "terminal.h"

#include "kernel.h"
#include "memory.h"
#include "disk.h"
#include "keyboard.h"
#include "kapi.h"
#include "scheduler.h"

#define USER_LOAD_ADDR 0x00400000   // user.ld 
#define USER_ARGS_ADDR 0x00500000   // pick any address outside the program's own range

void cd(char* dir);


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
inode_t* bin_dir = 0;
inode_t* usr_bin_dir = 0;

char cwd_path[10][INODE_MAX_NAMESZ] = {0};
uint64_t cwd_path_level = 0;
uint64_t cwd_path_max = 10;

uint8_t cx;
uint8_t cy;

char input_buffer[128];
uint64_t input_buffer_len = 0;

static kernel_context_t launch_ctx;
static int last_exit_code = 0;

// Get cursor x and y from VGA port
void get_cxcy(void)
{
    uint32_t xy = get_cursor_pos();
    uint32_t x = xy >> 16;
    uint32_t y = xy & 0xFFFF;
    cx = (uint8_t)x;
    cy = (uint8_t)y;
}

// clear the cwd path
void setcwd_root(void)
{
    memset((void*)cwd_path, 0x00, sizeof(cwd_path));
    cwd_path_level = 0;

    strncpy(cwd_path[cwd_path_level++], "", INODE_MAX_NAMESZ);
}

// append a directory path to the current path (separates / automatically)
void addcwd(char* path)
{
    if (!*path)
        return;

    if (*path == '/')
        path++;

    while (*path)
    {
        if (cwd_path_level == cwd_path_max)
            break;

        strncpyb(cwd_path[cwd_path_level++], path, &path, INODE_MAX_NAMESZ, '/');
        path++;
    }
}

void cdup(void)
{
    if (cwd_path_level == 1)
        return;

    char dir[9 * (INODE_MAX_NAMESZ+1) + 1];
    memset(dir, 0, 9 * (INODE_MAX_NAMESZ+1) + 1);

    uint64_t p = 0;

    for (uint64_t i = 0; i < cwd_path_level - 1; i++) {
        uint64_t s = 0;
        while (cwd_path[i][s])
            dir[p++] = cwd_path[i][s++];
        dir[p++] = '/';
    }

    cd(dir);
}

void cd(char* dir)
{
    if (!dir || !*dir)
        return;

    if (*dir == '/') {
        inode_t* search = get_file(NULL, dir);
        if (search) {
            cwd = search;
            setcwd_root();
            addcwd(dir);
        } else {
            printf("Path not found.\n\n");
        }
    } else {
        while (*dir == '.' && *(dir+1) == '.') {
            cdup();
            dir++;
            dir++;
            
            if (*dir == '/')
                dir++;
        }

        inode_t* search = get_file(cwd, dir);
        if (search) {
            cwd = search;
            addcwd(dir);
        } else {
            printf("Path not found.\n\n");
        }
    }
}

void mls(void)
{
    char cfname[INODE_MAX_NAMESZ];

    if (!cwd->modified) {
        printf("Target directory is empty.\n");
        return;
    }

    //printf("NAME         SIZE\n");

    for (uint64_t i = 0; i < cwd->modified; i++)
    {
        inode_t* child = get_file_from_index(cwd, i, cfname);
        if (inode_getFlags(child, INODE_FLAG_FOLDER))
            printf("%s\n", cfname);
        else
            printf("%s          %d BYTES\n", cfname, child->size);
    }
}




void do_process_exit(int code)
{
    //printf("exit: %d (%x)\n", code, &launch_ctx);
    last_exit_code = code;
    newline();
    restore_context(&launch_ctx, 1);    // return to midway through launch()
}


// Launch an executable / program in USER mode
void launch(inode_t* file)
{
    if (!inode_getFlags(file, INODE_FLAG_EXECUTABLE)) {
        printf("This file is not an executable!\n");
        newline();
        return;
    }

    clearchar();

    //newline();

    // allocate space for program
    uint64_t pages = (file->size + PAGE_SIZE - 1) / PAGE_SIZE;
    //printf("allocating (%d)...\n", pages);
    for (uint64_t i = 0; i < pages; i++) {
        uint64_t phys = alloc_page();   // assume success
        //printf("page: %x\n", phys);
        map_page(USER_LOAD_ADDR + i * PAGE_SIZE, phys, PAGE_WRITE | PAGE_USER);
    }

    // Create stack
    void* stack = kmalloc_flags(1024, PAGE_USER);
    void* stack_top = (void*)((uint64_t)stack + 1024);

    // Create args
    void* args_phys_page = (void*)alloc_page();
    map_page(USER_ARGS_ADDR, (uint64_t)args_phys_page, PAGE_WRITE | PAGE_USER);
    //strncpy((char*)USER_ARGS_ADDR, args, PAGE_SIZE); // not passing args just yet

    // load program
    //printf("loading %d bytes...\n", file->size);
    char buffer[24] = {0};
    bool_t result = inode_read(file, 0, file->size, (void*)USER_LOAD_ADDR);
    //printf("load result: %d %x %x %x\n", result, buffer[0], buffer[1], buffer[2]);

    // enter
    //printf("launching...\n");
    //int (*entry)(kernel_api_t* api, char* args) = (int (*)(kernel_api_t* api, char* args))USER_LOAD_ADDR;
    //int return_code = entry(&kapi, NULL);
    void (*entry0)(char* args) = (void (*)(char* args))USER_LOAD_ADDR;

    //printf("launch context: %x\n", &launch_ctx);

    if (save_context(&launch_ctx) == 0) {
        // on first return:
        jump_usermode(entry0, (void*)((uint64_t)stack + 1024), 0);
        // ^^ halts until exit()
    }
    // on second return:
   
    // free memory
    //printf("freeing...\n");
    for (uint64_t i = 0; i < pages; i++) {
        uint64_t phys = unmap_page(USER_LOAD_ADDR + i * PAGE_SIZE);
        free_page(phys);
    }
    kfree(stack);
        
    //printf("\nProgram exitted with exit code %x (%d)\n", return_code, return_code);
    //printf("\nProgram exitted.\n");
}

void execute(void)
{
    newline();
    set_cursor_pos(-1, -1);

    char command[64] = {0};
    uint8_t p = 0;
    uint8_t s = 0;
    bool_t first_char = false;
    while (s < 63 && p < input_buffer_len && input_buffer[p]) {
        if (input_buffer[p] != ' ') {
            first_char = true;
            command[s++] = input_buffer[p];
        } else if (first_char) {
            p++;
            break;
        }

        p++;
    }

    if (!command[0])
        return;

    char args[256] = {0};
    uint8_t q = 0;
    while (q < 255 && p + q < input_buffer_len && input_buffer[p + q] != ' ' && input_buffer[p + q]) {
        args[q] = input_buffer[p + q];
        q++;
    }

    
    // builtin
    if (!strncmp(command, "cd", 64)) {
        // change directory
        cd(args);
        //newline();
        return;
    }
    else if (!strncmp(command, "mls", 64)) {
        mls();
        newline();
        return;
    }

    // search /bin
    bool_t found = false;

    if (!bin_dir)
        bin_dir = get_file(NULL, "/bin");
    if (bin_dir) {
        inode_t* prog = get_file(bin_dir, command);
        if (prog) {
            launch(prog);
            found = true;
        }
    } else {
        printf("System Error: /bin not found!\n");
    }

    if (found)
        return;

    // search /usr/bin
    if (!usr_bin_dir)
        usr_bin_dir = get_file(NULL, "/bin");
    if (usr_bin_dir) {
        inode_t* prog = get_file(usr_bin_dir, command);
        if (prog) {
            launch(prog);
            found = true;
        }
    } else {
        printf("System Error: /bin not found!\n");
    }

    if (found)
        return;

    // search cwd
    inode_t* prog = get_file(cwd, command);
    if (prog) {
        launch(prog);
        found = true;
    }

    if (found)
        return;

    printf("Command not found: %s\n", command);
    newline();
    return;
}

void prompt(void)
{
    newline();
    while (1) {
        cursor_return();
        //clear_line();
        set_text_colour(col_white);

        putc('@');
        for (uint64_t i = 0; i < cwd_path_level; i++)
            printf("%s/", cwd_path[i]);
        putc('>');
        putc(' ');

        for (uint8_t i = 0; i < input_buffer_len; i++) {
            putc(input_buffer[i]); cx++;
        }

        get_cxcy();
        set_cursor_pos(cx, cy);

        putc(' ');

        // wait for character
        char c = getchar();

        if (c == KEY_BACKSPACE && input_buffer_len) {
            input_buffer_len--;
            continue;
        }

        if (c == KEY_RETURN) {
            execute();
            input_buffer_len = 0;
            continue;
        }

        if (!isprintable(c))
            continue;

        if (input_buffer_len < 256 && cx < 78)
            input_buffer[input_buffer_len++] = c;
    }
}


void terminal_init(void)
{
    clear_screen();

    bin_dir = get_file(NULL, "/bin");
    usr_bin_dir = get_file(NULL, "/usr/bin");

    newline();
    set_text_colour(col_cyan);
    for (uint8_t i = 0; i < 10; i++)
        printf(art[i]);

    cd("/");
    prompt();
}