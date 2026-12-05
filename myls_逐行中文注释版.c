#define _XOPEN_SOURCE 700 // 启用 XSI 相关接口声明，让后面使用的 wcwidth() 等函数能被正确声明；必须放在所有头文件之前。
#include<wchar.h> // 提供宽字符类型 wchar_t、字符转换状态 mbstate_t，以及 mbrtowc()、wcwidth() 等函数声明。
#include<stdio.h> // 提供 printf()、snprintf()、fprintf() 等标准输入输出函数。
#include<string.h> // 提供 strlen()、strcpy()、strcmp()、strcoll()、strrchr()、memset() 等字符串和内存处理函数。
#include<stdlib.h> // 提供 malloc()、realloc()、free() 等动态内存管理函数。
#include<dirent.h> // 提供 DIR、opendir()、readdir()、closedir() 等目录读取功能。
#include<sys/stat.h> // 提供 struct stat、文件类型判断宏 S_ISDIR() 等文件状态信息。
#include<fcntl.h> // 提供文件相关常量和接口；本程序通过它使用 AT_SYMLINK_NOFOLLOW。
#include<pwd.h> // 提供 struct passwd 和 getpwuid()，用于把用户 ID 转换成用户名。
#include<grp.h> // 提供 struct group 和 getgrgid()，用于把组 ID 转换成组名。
#include<time.h> // 提供 struct tm、localtime()、strftime()，用于处理和格式化文件时间。
#include<errno.h> // 提供 errno 和相关错误信息，让程序判断系统调用失败原因。
#include<stdint.h> // 提供 SIZE_MAX，递归拼接路径时用它检查整数长度是否可能溢出。
#include<unistd.h> // 提供 isatty()、STDOUT_FILENO 等终端和文件描述符相关接口。
#include<sys/ioctl.h> // 提供 ioctl()、struct winsize 和 TIOCGWINSZ，用来获取终端窗口大小。
#include<locale.h> // 提供 setlocale() 和 LC_ALL，让程序按系统语言环境处理中文等多字节字符。
typedef struct  // 定义一个结构体类型，专门保存命令行选项。
{ // 开始当前函数、循环、判断或其他代码块。
    int show_all; // 是否显示隐藏文件，对应 -a。
    int long_format; // 是否使用详细列表格式，对应 -l。
    int recursive; // 是否递归进入子目录，对应 -R。
    int sort_time; // 是否按修改时间排序，对应 -t。
    int reverse; // 是否反转当前排序结果，对应 -r。
    int show_inode; // 是否显示文件 inode 编号，对应 -i。
    int show_blocks; // 是否显示文件占用的磁盘块，对应 -s。
}options; // 给这个结构体类型起名为 options，后面可以直接用 options 声明变量。
typedef struct  // 定义另一个结构体类型，用来保存一个文件的名称和状态信息。
{ // 开始当前函数、循环、判断或其他代码块。
    char* name; // 保存文件名；这里使用指针，因为每个文件名长度不固定，需要单独分配空间。
    struct stat st; // 保存文件的 stat 信息，例如权限、大小、inode、所属用户和修改时间。
}fileinfo; // 把这个结构体类型命名为 fileinfo。
int is_compress(const char * name) // 定义函数，判断文件名是否属于常见压缩文件后缀。
{ // 开始当前函数、循环、判断或其他代码块。
    const char * p=strrchr(name,'.'); // 从文件名中找到最后一个点号，得到最后一个扩展名的起始位置。
    if(p==NULL) // 如果没有找到点号，说明文件名没有扩展名。
    { // 开始当前函数、循环、判断或其他代码块。
        return 0; // 返回 0，表示它不是这里列出的压缩文件。
    } // 结束当前代码块。
    return (strcmp(p,".zip")==0||strcmp(p,".gz")==0 // 比较扩展名是否为 .zip 或 .gz；strcmp 相等时返回 0，所以这里使用 ==0。
    ||strcmp(p,".tar")==0||strcmp(p,".rar")==0 // 继续检查 .tar 或 .rar 后缀；|| 表示只要有一个条件成立就算匹配。
    ||strcmp(p,".7z")==0||strcmp(p,".xz")==0 // 继续检查 .7z 或 .xz 后缀。
    ||strcmp(p,".bz2")==0); // 最后检查 .bz2；所有条件都不匹配时整个表达式返回假。
} // 结束当前代码块。
int display_width(const char *name) // 定义计算文件名终端显示宽度的函数；它计算的是屏幕占几格，不是字符串占几个字节。
{ // 开始当前函数、循环、判断或其他代码块。
    int width=0; // 初始化总显示宽度，后面每读到一个字符就把它占用的列数累加进来。
    mbstate_t state={0}; // 初始化多字节字符转换状态；mbrtowc() 需要它记录转换过程。

    while(*name!='\0') // 只要 name 当前指向的字符不是字符串结束符，就继续处理文件名。
    { // 开始当前函数、循环、判断或其他代码块。
        wchar_t wc; // 准备一个宽字符变量，用来接收转换后的完整字符。
        size_t n=mbrtowc(&wc,name,MB_CUR_MAX,&state); // 把 name 指向的 UTF-8 多字节字符转换成宽字符；返回值 n 表示这个字符占用的字节数。

        if(n==(size_t)-1||n==(size_t)-2) // 判断转换是否失败，或当前字节还不足以组成一个完整字符。
        { // 开始当前函数、循环、判断或其他代码块。
            width++; // 遇到无法正常转换的字节时，暂时按占用一个显示位置处理。
            name++; // 把字符串指针向后移动一个字节，避免卡在同一个错误字节上反复处理。
            memset(&state,0,sizeof(state)); // 清空转换状态，避免上一次失败的状态影响后面的字符。
            continue; // 结束本轮循环，回到 while 继续读取后面的内容。
        } // 结束当前代码块。

        int w=wcwidth(wc); // 计算这个宽字符在终端中占用多少列；普通英文通常为 1，常见中文通常为 2。
        width+=(w<0?1:w); // 把字符显示宽度加到总宽度；如果 wcwidth() 返回负数，就暂时按 1 处理。
        name+=n; // 按这个字符实际占用的字节数移动指针，跳过已经转换过的整个字符。
    } // 结束当前代码块。

    return width; // 返回整个文件名在终端中占用的显示宽度。
} // 结束当前代码块。
int cmp_name(const void * p1,const void * p2) // 定义 qsort() 使用的文件名比较函数；参数类型必须是 const void *。
{ // 开始当前函数、循环、判断或其他代码块。
    const fileinfo * a=p1; // 把 qsort() 传来的第一个元素地址转换成 fileinfo 指针，方便访问文件名。
    const fileinfo * b=p2; // 把第二个元素地址也转换成 fileinfo 指针。
    return strcoll(a->name,b->name); // 按照当前语言环境的排序规则比较两个文件名；返回值供 qsort() 决定先后顺序。
} // 结束当前代码块。
int cmp_time(const void * p1,const void * p2) // 定义按修改时间排序的比较函数，供 qsort() 调用。
{ // 开始当前函数、循环、判断或其他代码块。
    const fileinfo * a=p1; // 取得第一个文件信息。
    const fileinfo * b=p2; // 取得第二个文件信息。
    if(a->st.st_mtim.tv_sec>b->st.st_mtim.tv_sec) // 先比较修改时间的秒部分；秒数越大，文件修改时间越新。
    { // 开始当前函数、循环、判断或其他代码块。
        return -1; // 返回 -1，表示 a 应该排在 b 前面，也就是较新的文件在前。
    } // 结束当前代码块。
    if(a->st.st_mtim.tv_sec<b->st.st_mtim.tv_sec) // 如果 a 的秒数更小，说明 a 更旧。
    { // 开始当前函数、循环、判断或其他代码块。
        return 1; // 返回 1，表示 a 应该排在 b 后面。
    } // 结束当前代码块。
    if(a->st.st_mtim.tv_nsec>b->st.st_mtim.tv_nsec) // 秒数相同时，再比较纳秒部分，提高时间比较精度。
    { // 开始当前函数、循环、判断或其他代码块。
        return -1; // a 的纳秒部分更大，说明 a 的修改时间更晚。
    } // 结束当前代码块。
    if(a->st.st_mtim.tv_nsec<b->st.st_mtim.tv_nsec) // a 的纳秒部分更小，说明 a 的修改时间更早。
    { // 开始当前函数、循环、判断或其他代码块。
        return 1; // 结束当前函数，并把这里的结果返回给调用者。
    } // 结束当前代码块。
    return strcoll(a->name,b->name); // 如果修改时间完全相同，就退回到按文件名排序，保证结果有确定顺序。
} // 结束当前代码块。
int listori(const char *s,options *opt) // 定义目录列表函数；s 是目录路径，opt 保存用户选择的选项。
{ // 开始当前函数、循环、判断或其他代码块。
    DIR*dir=opendir(s); // 打开路径 s 对应的目录，成功后返回目录流指针。
    if(dir==NULL) // 检查目录是否打开失败。
    { // 开始当前函数、循环、判断或其他代码块。
        perror(s); // 输出打开目录失败的具体系统错误信息，s 用来指出哪个路径失败。
        return 1; // 返回 1，告诉调用者本次目录读取失败。
    } // 结束当前代码块。
    struct dirent* entry; // 声明目录项指针，每次 readdir() 会让它指向一个目录项。
    fileinfo* files=NULL; // 声明 fileinfo 数组指针，开始时没有申请内存，所以设为 NULL。
    size_t count=0; // 记录已经保存了多少个文件。
    size_t maxsave=0; // 记录 files 数组当前最多能容纳多少个文件。
    int failed=0; // 记录是否发生了需要终止当前处理的错误，例如内存申请失败。
    int errored=0; // 记录目录读取或获取文件信息时是否出现错误。
    for(;;) // 开始循环，不断读取目录中的下一项，直到读完或发生需要退出的情况。
    { // 开始当前函数、循环、判断或其他代码块。
        errno=0; // 每次调用 readdir() 前先把 errno 清零，以便区分正常读完和真正出错。
        entry=readdir(dir); // 读取下一个目录项；返回 NULL 可能表示读完，也可能表示读取失败。
        if(entry==NULL) // 判断是否没有读到目录项。
        { // 开始当前函数、循环、判断或其他代码块。
            if(errno!=0) // 如果 readdir() 返回 NULL，再检查 errno 是否被设置。
            { // 开始当前函数、循环、判断或其他代码块。
                perror("readdir"); // 输出 readdir() 对应的错误信息。
                errored=1; // 记录发生过目录读取错误，最后通过返回值报告。
            } // 结束当前代码块。
            break; // 退出读取循环；正常读完和发生读取错误都会走到这里。
        } // 结束当前代码块。
        if(!opt->show_all&&entry->d_name[0]=='.') // 如果用户没有指定 -a，并且文件名以点号开头，就不显示它。
        { // 开始当前函数、循环、判断或其他代码块。
            continue; // 跳过当前隐藏文件，直接读取下一个目录项。
        } // 结束当前代码块。
        struct stat st; // 准备一个 stat 结构体，保存当前目录项对应文件的属性。
        if((fstatat(dirfd(dir),entry->d_name,&st,AT_SYMLINK_NOFOLLOW))==-1) // 通过目录文件描述符和文件名获取文件属性；AT_SYMLINK_NOFOLLOW 表示不跟随符号链接。
        { // 开始当前函数、循环、判断或其他代码块。
            perror(entry->d_name); // 获取属性失败时，输出当前文件名对应的错误信息。
            errored=1; // 记录文件属性读取失败。
            continue; // 跳过当前文件，继续处理目录中的其他文件。
        } // 结束当前代码块。
        if(count==maxsave) // 判断数组是否已经装满；装满后需要扩容才能保存新文件。
        { // 开始当前函数、循环、判断或其他代码块。
            size_t newsize=((maxsave==0)?8:maxsave*2); // 计算新的容量：第一次分配 8 个元素，之后每次把容量扩大一倍。
            fileinfo* ppp=realloc(files,newsize*sizeof(*files)); // 用 realloc() 调整数组大小；成功后返回新地址，失败时原数组仍然有效。
            if(ppp==NULL) // 检查扩容是否失败。
            { // 开始当前函数、循环、判断或其他代码块。
                perror("realloc"); // 输出 realloc() 失败的原因。
                failed=1; // 记录严重错误，后面不再继续正常输出。
                break; // 退出读取循环，避免继续向没有空间的数组写数据。
            } // 结束当前代码块。
            files=ppp; // 把扩容成功后的新地址保存回 files。
            maxsave=newsize; // 更新数组当前容量。
        } // 结束当前代码块。
        files[count].name=malloc(strlen(entry->d_name)+1); // 为当前文件名申请 strlen+1 个字节，最后的 1 用来保存字符串结束符。
        if(files[count].name==NULL) // 检查文件名内存是否申请成功。
        { // 开始当前函数、循环、判断或其他代码块。
            perror("malloc"); // 输出 malloc() 失败的原因。
            failed=1; // 记录严重错误。
            break; // 退出读取循环。
        } // 结束当前代码块。
        strcpy(files[count].name,entry->d_name); // 把目录项中的文件名复制到刚申请的内存中，避免依赖 readdir() 内部缓冲区。
        files[count].st=st; // 把刚才获取的文件属性复制到当前 fileinfo 元素中。
        count++; // 已成功保存一个文件，文件数量加 1。
    } // 结束当前代码块。
    if(closedir(dir)==-1) // 目录读取结束后关闭目录流，释放系统资源。
    { // 开始当前函数、循环、判断或其他代码块。
        perror(s); // 关闭目录失败时输出错误信息。
        failed=1; // 记录关闭目录失败。
    } // 结束当前代码块。
    if(!failed&&count>1) // 只有没有发生严重错误，并且至少有两个文件时，才需要排序。
    { // 开始当前函数、循环、判断或其他代码块。
        if(opt->sort_time) // 如果用户指定了 -t，就按照修改时间排序。
        { // 开始当前函数、循环、判断或其他代码块。
            qsort(files,count,sizeof(*files),cmp_time); // 使用 qsort() 对 files 数组排序，比较规则由 cmp_time 决定。
        } // 结束当前代码块。
        else // 没有指定 -t 时，默认按照文件名排序。
        { // 开始当前函数、循环、判断或其他代码块。
            qsort(files,count,sizeof(*files),cmp_name); // 使用 cmp_name 作为比较函数，按文件名排序。
        } // 结束当前代码块。
    } // 结束当前代码块。
    if(!failed) // 只有前面没有发生严重错误，才继续进行输出。
    { // 开始当前函数、循环、判断或其他代码块。
        if(!failed&&opt->recursive) // 如果启用了递归选项，就需要先显示当前正在列出的目录路径。
        { // 开始当前函数、循环、判断或其他代码块。
            printf("%s:\n",s); // 打印目录路径和冒号，效果类似 ls -R。
        } // 结束当前代码块。
        if(opt->long_format||opt->show_blocks) // 如果使用 -l 或 -s，需要先输出目录占用磁盘块的总数。
        { // 开始当前函数、循环、判断或其他代码块。
            long long total=0; // 用 long long 保存所有文件的磁盘块数量之和，避免普通 int 不够用。
            for(size_t i=0;i<count;i++) // 遍历本目录中保存的所有文件信息。
            { // 开始当前函数、循环、判断或其他代码块。
                total+=files[i].st.st_blocks; // 把当前文件的 st_blocks 加到总数中。
            } // 结束当前代码块。
            printf("total %lld\n",(total+1)/2); // 输出 total；Linux 的 st_blocks 通常以 512 字节为单位，这里除以 2 转成 1 KiB 块数并向上取整。
        } // 结束当前代码块。
        int color=isatty(STDOUT_FILENO); // 判断标准输出是否连接着终端；连接终端时才适合使用颜色和多列布局。
        int terminal_width=80; // 先给终端宽度一个默认值 80，获取真实宽度失败时就使用它。
        if(color) // 只有输出目标是终端时，才尝试读取终端窗口宽度。
        { // 开始当前函数、循环、判断或其他代码块。
            struct winsize ws; // 定义 winsize 结构体，用来接收终端的行数和列数。
            if(ioctl(STDOUT_FILENO,TIOCGWINSZ,&ws)==0&&ws.ws_col>0) // 调用 ioctl 获取终端窗口大小，并确认获取成功且列数大于 0。
            { // 开始当前函数、循环、判断或其他代码块。
                terminal_width=ws.ws_col; // 把终端实际列数保存为 terminal_width。
            } // 结束当前代码块。
        } // 结束当前代码块。
        int size_width=1; // 记录详细格式中“文件大小”这一列需要的最大字符宽度，先至少预留 1 位。
        if(opt->long_format) // 只有使用 -l 时，才需要计算详细列表中的文件大小列宽。
        { // 开始当前函数、循环、判断或其他代码块。
            for(size_t i=0;i<count;i++) // 遍历所有文件，找出最长的文件大小数字。
            { // 开始当前函数、循环、判断或其他代码块。
                char size_buf[32]; // 准备字符数组，临时保存转换后的文件大小字符串。
                snprintf(size_buf,sizeof(size_buf),"%lld",(long long)files[i].st.st_size); // 把文件大小整数转换成十进制字符串，方便计算它有多少位数字。
                int len=strlen(size_buf); // 计算文件大小字符串的字符长度。
                if(len>size_width) // 如果当前文件大小的位数超过已记录的最大宽度，就更新最大宽度。
                { // 开始当前函数、循环、判断或其他代码块。
                    size_width=len; // 把最大文件大小列宽更新为当前长度。
                } // 结束当前代码块。
            } // 结束当前代码块。
        } // 结束当前代码块。
        int link_width=1; // 记录硬链接数这一列需要的最大宽度。
        if(opt->long_format) // 只有 -l 详细格式才显示硬链接数。
        { // 开始当前函数、循环、判断或其他代码块。
            for(size_t i=0;i<count;i++) // 遍历所有文件，统计硬链接数的最大位数。
            { // 开始当前函数、循环、判断或其他代码块。
                char link_buf[32]; // 准备临时字符数组，保存硬链接数转换后的字符串。
                snprintf(link_buf,sizeof(link_buf),"%lu",(unsigned long)files[i].st.st_nlink); // 把 st_nlink 转成无符号长整数格式的十进制字符串。
                int len=strlen(link_buf); // 计算转换后的硬链接数字符串长度。
                if(len>link_width) // 如果当前长度更大，就更新最大列宽。
                { // 开始当前函数、循环、判断或其他代码块。
                    link_width=len; // 保存新的最大硬链接数列宽。
                } // 结束当前代码块。
            } // 结束当前代码块。
        } // 结束当前代码块。
        int user_width=1; // 记录用户名这一列的最大宽度。
        int group_width=1; // 记录组名这一列的最大宽度。
        if(opt->long_format) // 只有 -l 详细格式才需要计算用户名和组名列宽。
        { // 开始当前函数、循环、判断或其他代码块。
            for(size_t i=0;i<count;i++) // 遍历所有文件，检查每个文件对应的用户和组名称长度。
            { // 开始当前函数、循环、判断或其他代码块。
                struct passwd * pw=getpwuid(files[i].st.st_uid); // 根据文件的用户 ID 查询用户名。
                struct group * gr=getgrgid(files[i].st.st_gid); // 根据文件的组 ID 查询组名。
                int len1; // 保存当前用户名或用户 ID 的显示长度。
                int len2; // 保存当前组名或组 ID 的显示长度。
                char id_buf[32]; // 准备一个临时缓冲区；查不到用户名或组名时，用它保存数字 ID。
                if(pw!=NULL) // 判断是否成功查到用户名。
                { // 开始当前函数、循环、判断或其他代码块。
                    len1=strlen(pw->pw_name); // 查到用户名时，计算用户名字符串的长度。
                } // 结束当前代码块。
                else // 查不到用户名时，使用用户 ID 数字代替用户名。
                { // 开始当前函数、循环、判断或其他代码块。
                    snprintf(id_buf,sizeof(id_buf),"%lld",(long long)files[i].st.st_uid); // 把用户 ID 转换成十进制字符串，放入 id_buf。
                    len1=strlen(id_buf); // 计算用户 ID 字符串的长度。
                } // 结束当前代码块。
                if(gr!=NULL) // 判断是否成功查到组名。
                { // 开始当前函数、循环、判断或其他代码块。
                    len2=strlen(gr->gr_name); // 查到组名时，计算组名字符串的长度。
                } // 结束当前代码块。
                else // 查不到组名时，使用组 ID 数字代替组名。
                { // 开始当前函数、循环、判断或其他代码块。
                    snprintf(id_buf,sizeof(id_buf),"%lld",(long long)files[i].st.st_gid); // 把组 ID 转换成十进制字符串。
                    len2=strlen(id_buf); // 计算组 ID 字符串的长度。
                } // 结束当前代码块。
                if(len1>user_width) // 如果当前用户名或用户 ID 比之前记录的更长，就更新最大宽度。
                { // 开始当前函数、循环、判断或其他代码块。
                    user_width=len1; // 记录新的用户名列宽。
                } // 结束当前代码块。
                if(len2>group_width) // 如果当前组名或组 ID 更长，就更新组名列宽。
                { // 开始当前函数、循环、判断或其他代码块。
                    group_width=len2; // 记录新的组名列宽。
                } // 结束当前代码块。
            } // 结束当前代码块。
        } // 结束当前代码块。
        int inode_width=1; // 记录 inode 编号这一列的最大宽度。
        int block_width=1; // 记录磁盘块数量这一列的最大宽度。
        for(size_t i=0;i<count;i++) // 遍历文件，分别统计 inode 和磁盘块数字段需要的宽度。
        { // 开始当前函数、循环、判断或其他代码块。
            char inode_buf[32]; // 准备临时数组，保存 inode 编号转换后的字符串。
            char blocks_buf[32]; // 准备临时数组，保存磁盘块数量转换后的字符串。
            if(opt->show_inode) // 只有指定 -i 时，才需要统计 inode 列宽。
            { // 开始当前函数、循环、判断或其他代码块。
                snprintf(inode_buf,sizeof(inode_buf),"%lu",(unsigned long)files[i].st.st_ino); // 把 inode 编号转换成十进制字符串。
                int len=strlen(inode_buf); // 计算 inode 字符串长度。
                if(len>inode_width) // 如果当前 inode 位数更长，就更新列宽。
                { // 开始当前函数、循环、判断或其他代码块。
                    inode_width=len; // 保存新的 inode 列宽。
                } // 结束当前代码块。
            } // 结束当前代码块。
            if(opt->show_blocks) // 只有指定 -s 时，才需要统计磁盘块列宽。
            { // 开始当前函数、循环、判断或其他代码块。
                snprintf(blocks_buf,sizeof(blocks_buf),"%lld",((long long)files[i].st.st_blocks+1)/2); // 把磁盘块数量转换成字符串；这里与输出时一样，将 512 字节块换算成 1 KiB 单位。
                int len=strlen(blocks_buf); // 计算磁盘块数字符串长度。
                if(len>block_width) // 如果当前磁盘块数字符串更长，就更新列宽。
                { // 开始当前函数、循环、判断或其他代码块。
                    block_width=len; // 保存新的磁盘块列宽。
                } // 结束当前代码块。
            } // 结束当前代码块。
        
        } // 结束当前代码块。
        if(color&&!opt->long_format) // 当输出到终端且没有使用 -l 时，进入多列排列模式；详细格式仍按逐行方式输出。
        { // 开始当前函数、循环、判断或其他代码块。
            int extra_width=0; // 记录文件名前面额外信息所占的宽度，例如 inode 或磁盘块数字段。
            if(opt->show_blocks) // 如果启用了 -s，就要把磁盘块列宽和它后面的一个空格算进去。
            { // 开始当前函数、循环、判断或其他代码块。
                extra_width+=block_width+1; // 把磁盘块数字段及其后面的空格宽度加入额外宽度。
            } // 结束当前代码块。
            if(opt->show_inode) // 如果启用了 -i，就要把 inode 列宽和它后面的空格算进去。
            { // 开始当前函数、循环、判断或其他代码块。
                extra_width+=inode_width+1; // 把 inode 数字段及其后面的空格宽度加入额外宽度。
            } // 结束当前代码块。
            size_t max_col=(terminal_width+3)/(extra_width+4); // 根据终端宽度和额外字段宽度，先估算最多可能放多少列；后面还会按真实文件名宽度继续校验。
            if(max_col>count) // 如果估算列数超过文件总数，就没有必要分出比文件数还多的列。
            { // 开始当前函数、循环、判断或其他代码块。
                max_col=count; // 最多只需要文件数量这么多列。
            } // 结束当前代码块。
            if(max_col==0) // 防止 max_col 变成 0；至少保留一列。
            { // 开始当前函数、循环、判断或其他代码块。
                max_col=1; // 把列数下限设为 1，保证后面数组和计算有有效列数。
            } // 结束当前代码块。
            int * col_width=malloc(max_col*sizeof(*col_width)); // 动态申请 col_width 数组，每个元素用来保存一列的最大宽度。
            if(col_width==NULL) // 检查列宽数组是否申请失败。
            { // 开始当前函数、循环、判断或其他代码块。
                perror("malloc"); // 输出动态内存申请失败的原因。
                failed=1; // 记录严重错误，后面跳过多列输出。
            } // 结束当前代码块。
            else // 申请成功后，进入真正计算列数和列宽的部分。
          { // 开始当前函数、循环、判断或其他代码块。
            size_t cols=max_col; // 先从估算出的最大列数开始尝试。
            size_t rows=0; // 保存当前列数对应需要的行数。
            while(1) // 不断尝试当前列数，直到总宽度能放进终端或只剩一列。
            { // 开始当前函数、循环、判断或其他代码块。
                rows=(count+cols-1)/cols; // 向上取整计算行数；例如 10 个文件分 3 列，需要 4 行。
                int total_width=3*(cols-1); // 先计算列与列之间的间距；当前代码按每个列间隔 3 个空格计算。
                for(int col=0;col<cols;col++) // 逐列计算每一列实际需要的宽度。
                { // 开始当前函数、循环、判断或其他代码块。
                    int name_width=1; // 当前列的文件名最大宽度先设为 1，避免空列宽度为 0。
                    for(int row=0;row<rows;row++) // 遍历当前列对应的每一行，找出这一列中最长的文件名。
                    { // 开始当前函数、循环、判断或其他代码块。
                        int num=(col*rows)+row; // 根据列号和行号换算出 files 数组下标；这里采用按列填充的排列方式。
                        if(num>=count) // 检查下标是否超出文件数量；最后一列可能没有填满。
                        { // 开始当前函数、循环、判断或其他代码块。
                            continue; // 没有对应文件时跳过本次循环，继续检查当前列下一行。
                        } // 结束当前代码块。
                        int j=(opt->reverse ? count-1-num : num); // 如果启用了 -r，就从数组末尾反向取文件；否则按正常顺序取。
                        int len=display_width(files[j].name); // 计算当前文件名在终端中实际占用的显示宽度，中文不会再按 UTF-8 字节数误算。
                        if(len>name_width) // 如果当前文件名比之前记录的最长文件名更宽，就更新最大宽度。
                        { // 开始当前函数、循环、判断或其他代码块。
                            name_width=len; // 保存当前列新的最大文件名宽度。
                        } // 结束当前代码块。
                    } // 结束当前代码块。
                    col_width[col]=name_width+extra_width; // 当前列总宽度等于最长文件名宽度加上前面 inode、磁盘块等额外字段宽度。
                    total_width+=col_width[col]; // 把当前列宽度加到所有列的总宽度中。
                } // 结束当前代码块。
                if(total_width<=terminal_width||cols==1) // 如果所有列加间距后的总宽度没有超过终端宽度，或者已经只剩一列，就可以停止尝试。
                { // 开始当前函数、循环、判断或其他代码块。
                    break; // 结束 while 循环，当前列数可以使用。
                } // 结束当前代码块。
                cols--; // 当前总宽度放不下时减少一列，再重新计算行数和每列宽度。
            } // 结束当前代码块。
            for(int row=0;row<rows;row++) // 按行开始输出；外层循环控制当前输出第几行。
            { // 开始当前函数、循环、判断或其他代码块。
                for(int col=0;col<cols;col++) // 内层循环按列输出当前行中的文件。
                { // 开始当前函数、循环、判断或其他代码块。
                    int num=col*rows+row; // 根据当前行号和列号计算文件在数组中的下标。
                    if(num>=count) // 检查下标是否超过文件数量，避免访问数组范围之外的元素。
                    { // 开始当前函数、循环、判断或其他代码块。
                        continue; // 当前这个位置没有文件，跳过它。
                    } // 结束当前代码块。
                    int j=opt->reverse ? count-1-num : num; // 根据 -r 决定实际读取正常顺序还是反向顺序的文件。
                    struct stat st=files[j].st; // 复制当前文件的 stat 信息，后面判断类型和显示 inode 等信息会用到。
                    char * name=files[j].name; // 取得当前文件名，后面用于输出和判断扩展名。
                    int out_width=0; // 记录当前文件已经输出了多少个显示位置，后面用它计算需要补多少空格。
                    if(opt->show_inode) // 如果启用了 -i，就先输出 inode 编号。
                    { // 开始当前函数、循环、判断或其他代码块。
                        printf("%*lu ",inode_width,(unsigned long)st.st_ino); // 按照 inode_width 右对齐输出 inode 编号，并在后面输出一个空格。
                        out_width+=inode_width+1; // 把 inode 数字和后面的空格计入已输出宽度。
                    } // 结束当前代码块。
                    if(opt->show_blocks) // 如果启用了 -s，就输出文件占用的磁盘块数量。
                    { // 开始当前函数、循环、判断或其他代码块。
                        printf("%*lld ",block_width,((long long)st.st_blocks+1)/2); // 按照 block_width 右对齐输出磁盘块数量，并在后面输出一个空格。
                        out_width+=block_width+1; // 把磁盘块数字和后面的空格计入已输出宽度。
                    } // 结束当前代码块。
                    if(S_ISDIR(st.st_mode)) // 判断当前文件是不是目录，目录使用蓝色显示。
                    { // 开始当前函数、循环、判断或其他代码块。
                        printf("\033[1;34m"); // 输出蓝色 ANSI 颜色控制码。
                    } // 结束当前代码块。
                    else if(S_ISLNK(st.st_mode)) // 如果不是目录，再判断是不是符号链接。
                    { // 开始当前函数、循环、判断或其他代码块。
                        printf("\033[1;36m"); // 输出青色 ANSI 颜色控制码。
                    } // 结束当前代码块。
                    else if(st.st_mode&(S_IXUSR|S_IXGRP|S_IXOTH)) // 如果不是符号链接，再判断文件是否具有任何用户、组或其他人的执行权限。
                    { // 开始当前函数、循环、判断或其他代码块。
                        printf("\033[1;32m"); // 输出绿色 ANSI 颜色控制码，表示可执行文件。
                    } // 结束当前代码块。
                    else if(S_ISREG(st.st_mode)&&is_compress(name)) // 如果前面几种类型都不符合，再判断它是不是普通文件且扩展名属于压缩文件。
                    { // 开始当前函数、循环、判断或其他代码块。
                        printf("\033[1;31m"); // 输出红色 ANSI 颜色控制码，表示压缩文件。
                    } // 结束当前代码块。
                    printf("%s",name); // 输出文件名本身。
                    printf("\033[0m"); // 输出颜色重置控制码，避免后续终端文字继续沿用文件名颜色。
                    out_width+=display_width(name); // 把文件名实际占用的终端宽度加到 out_width 中，不能使用 strlen() 计算中文宽度。
                    if(col+1<cols&&(col+1)*rows+row<count) // 如果当前不是最后一列，并且右边确实还有文件，就需要补空格把下一列推到统一起始位置。
                    { // 开始当前函数、循环、判断或其他代码块。
                        int space=col_width[col]-out_width+3; // 计算需要补充的空格数：当前列宽减去已经输出的宽度，再加上列间距 3。
                        printf("%*s",space,""); // 用 %*s 输出指定宽度的空字符串，效果就是在文件名后面补空格。
                    } // 结束当前代码块。
                } // 结束当前行的列循环。
                printf("\n"); // 当前行的文件全部输出后换行，开始下一行。
            } // 结束当前代码块。
            free(col_width); // 释放之前为每列宽度动态申请的数组，避免内存泄漏。
          } // 结束多列输出分支。
        } // 结束当前代码块。
        else // 如果不满足终端多列输出条件，就进入普通逐项输出分支。
        { // 开始当前函数、循环、判断或其他代码块。
        for(size_t i=0;i<count;i++) // 逐个遍历文件数组，按行逐项输出。
        { // 开始当前函数、循环、判断或其他代码块。
            size_t j=(opt->reverse ? count-1-i : i); // 根据 -r 决定当前要输出的文件下标。
            struct stat st=files[j].st; // 取得当前文件的状态信息。
            const char * name=files[j].name; // 取得当前文件名；这里声明为 const char *，表示不通过这个指针修改文件名内容。
            if(opt->show_inode) // 如果启用了 -i，就输出 inode 编号。
            { // 开始当前函数、循环、判断或其他代码块。
            printf("%*lu ",inode_width,(unsigned long)st.st_ino); // 右对齐输出 inode 编号，并在后面留一个空格。
            } // 结束当前代码块。
            if(opt->show_blocks) // 如果启用了 -s，就输出磁盘块数量。
            { // 开始当前函数、循环、判断或其他代码块。
            printf("%*lld ",block_width,((long long)st.st_blocks+1)/2); // 右对齐输出磁盘块数量，并在后面留一个空格。
            } // 结束当前代码块。
            if(opt->long_format) // 如果启用了 -l，就输出详细文件信息。
            { // 开始当前函数、循环、判断或其他代码块。
                if(S_ISDIR(st.st_mode))printf("d"); // 目录的文件类型标记为 d。
                else if(S_ISREG(st.st_mode))printf("-"); // 普通文件的文件类型标记为 -。
                else if(S_ISLNK(st.st_mode))printf("l"); // 符号链接的文件类型标记为 l。
                else printf("?"); // 其他暂未单独处理的文件类型用 ? 表示。
                printf("%c",(st.st_mode&S_IRUSR)?'r':'-'); // 检查所有者的读权限，有权限输出 r，没有权限输出 -。
                printf("%c",(st.st_mode&S_IWUSR)?'w':'-'); // 检查所有者的写权限，有权限输出 w，没有权限输出 -。
                printf("%c",(st.st_mode&S_IXUSR)?'x':'-'); // 检查所有者的执行权限，有权限输出 x，没有权限输出 -。
                printf("%c",(st.st_mode&S_IRGRP)?'r':'-'); // 检查所属组的读权限。
                printf("%c",(st.st_mode&S_IWGRP)?'w':'-'); // 检查所属组的写权限。
                printf("%c",(st.st_mode&S_IXGRP)?'x':'-'); // 检查所属组的执行权限。
                printf("%c",(st.st_mode&S_IROTH)?'r':'-'); // 检查其他用户的读权限。
                printf("%c",(st.st_mode&S_IWOTH)?'w':'-'); // 检查其他用户的写权限。
                printf("%c",(st.st_mode&S_IXOTH)?'x':'-'); // 检查其他用户的执行权限。
                printf(" "); // 权限字符串输出完毕，输出一个空格分隔后面的字段。
                printf("%*lu ",link_width,(unsigned long)st.st_nlink); // 输出硬链接数量，按 link_width 右对齐，并在后面留一个空格。
                struct passwd *pw=getpwuid(st.st_uid); // 根据用户 ID 查询用户名。
                struct group *gr=getgrgid(st.st_gid); // 根据组 ID 查询组名。
                if(pw!=NULL) // 判断是否查到了用户名。
                { // 开始当前函数、循环、判断或其他代码块。
                    printf("%-*s ",user_width,pw->pw_name); // 查到用户名时，按 user_width 左对齐输出用户名。
                } // 结束当前代码块。
                else // 如果没有查到用户名，就使用数字用户 ID 代替。
                { // 开始当前函数、循环、判断或其他代码块。
                    printf("%-*u ",user_width,(unsigned int)st.st_uid); // 按 user_width 左对齐输出数字用户 ID。
                } // 结束当前代码块。
                if(gr!=NULL) // 判断是否查到了组名。
                { // 开始当前函数、循环、判断或其他代码块。
                    printf("%-*s ",group_width,gr->gr_name); // 查到组名时，按 group_width 左对齐输出组名。
                } // 结束当前代码块。
                else // 如果没有查到组名，就使用数字组 ID 代替。
                { // 开始当前函数、循环、判断或其他代码块。
                    printf("%-*u ",group_width,(unsigned int)st.st_gid); // 按 group_width 左对齐输出数字组 ID。
                } // 结束当前代码块。
                printf("%*lld ",size_width,(long long)st.st_size); // 按 size_width 右对齐输出文件大小，并在后面留一个空格。
                char buf[64]; // 准备字符数组，保存格式化后的日期时间字符串。
                struct tm * t=localtime(&st.st_mtime); // 把文件修改时间转换成本地时间结构体，方便格式化输出。
                if(t!=NULL) // 检查时间转换是否成功。
                { // 开始当前函数、循环、判断或其他代码块。
                    if(strftime(buf,sizeof(buf),"%b %e %H:%M",t)>0) // 按“月份 日期 时:分”的格式把时间写入 buf；返回值大于 0 表示成功。
                    { // 开始当前函数、循环、判断或其他代码块。
                        printf("%s ",buf); // 时间格式化成功，输出时间字符串和后面的空格。
                    } // 结束当前代码块。
                    else // 如果 strftime() 没有成功生成时间字符串，就进入备用处理。
                    { // 开始当前函数、循环、判断或其他代码块。
                        printf("? "); // 输出 ? 作为时间字段的占位符。
                    } // 结束当前代码块。
                } // 结束当前代码块。
                else // 如果 localtime() 返回 NULL，也就是时间转换失败，就进入这里。
                { // 开始当前函数、循环、判断或其他代码块。
                    printf("? "); // 输出 ? 表示无法显示时间。
                } // 结束当前代码块。
            } // 结束当前代码块。
            if(color) // 如果标准输出连接着终端，就可以给文件名添加颜色。
            { // 开始当前函数、循环、判断或其他代码块。
                if(S_ISDIR(st.st_mode)) // 判断当前文件是不是目录。
                { // 开始当前函数、循环、判断或其他代码块。
                    printf("\033[1;34m"); // 目录文件名使用蓝色显示。
                } // 结束当前代码块。
                else if(S_ISLNK(st.st_mode)) // 不是目录时，再判断是否为符号链接。
                { // 开始当前函数、循环、判断或其他代码块。
                    printf("\033[1;36m"); // 符号链接文件名使用青色显示。
                } // 结束当前代码块。
                else if(st.st_mode&(S_IXUSR|S_IXGRP|S_IXOTH)) // 不是符号链接时，检查文件是否有执行权限。
                { // 开始当前函数、循环、判断或其他代码块。
                    printf("\033[1;32m"); // 可执行文件名使用绿色显示。
                } // 结束当前代码块。
                else if(S_ISREG(st.st_mode)&&is_compress(name)) // 如果前面都不符合，再判断是否为普通压缩文件。
                { // 开始当前函数、循环、判断或其他代码块。
                    printf("\033[1;31m"); // 压缩文件名使用红色显示。
                } // 结束当前代码块。
            } // 结束当前代码块。
            printf("%s",name); // 输出文件名。
            if(color) // 如果输出目标是终端，需要恢复默认颜色。
            { // 开始当前函数、循环、判断或其他代码块。
                printf("\033[0m"); // 输出颜色重置控制码，防止影响后面的终端内容。
            } // 结束当前代码块。
            printf("\n"); // 每个文件单独占一行，输出换行符。
        } // 结束当前代码块。
        } // 结束当前代码块。
    } // 结束当前代码块。
    if(!failed&&opt->recursive) // 如果前面没有严重错误，并且启用了 -R，就开始递归处理子目录。
    { // 开始当前函数、循环、判断或其他代码块。
        for(size_t i=0;i<count;i++) // 遍历当前目录中保存的所有文件，寻找需要进入的子目录。
        { // 开始当前函数、循环、判断或其他代码块。
            size_t j=(opt->reverse? count-1-i : i); // 根据 -r 决定递归时按正常顺序还是反向顺序处理目录。
            const char * name=files[j].name; // 取得当前目录项的文件名。
            if(!S_ISDIR(files[j].st.st_mode)) // 只有目录才需要递归；普通文件和符号链接等都跳过。
            { // 开始当前函数、循环、判断或其他代码块。
                continue; // 当前文件不是目录，跳过它，继续检查下一个文件。
            } // 结束当前代码块。
            if((strcmp(name,"."))==0||(strcmp(name,".."))==0) // 跳过 . 和 ..，否则会不断进入当前目录或上一级目录，造成无限递归。
            { // 开始当前函数、循环、判断或其他代码块。
                continue; // 当前目录项是 . 或 ..，跳过它。
            } // 结束当前代码块。
            size_t len=strlen(s); // 计算当前目录路径的字符串长度。
            size_t n=strlen(name); // 计算子目录名称的字符串长度。
            size_t slash=(s[len-1]!='/'); // 判断父路径末尾是否已经有 /；没有就需要在拼接时补一个斜杠。
            if(n>SIZE_MAX-slash-1||len>SIZE_MAX-slash-n-1) // 检查拼接路径所需长度是否可能超过 size_t 能表示的最大值，避免长度计算溢出。
            { // 开始当前函数、循环、判断或其他代码块。
                fprintf(stderr,"path too long\n"); // 向标准错误输出路径过长的提示。
                failed=1; // 记录严重错误。
                break; // 停止继续拼接其他子目录路径。
            } // 结束当前代码块。
            char * path=malloc(len+n+slash+1); // 为完整子目录路径申请内存：父路径长度 + 可能需要的斜杠 + 子目录名长度 + 字符串结束符。
            if(path==NULL) // 检查路径内存是否申请成功。
            { // 开始当前函数、循环、判断或其他代码块。
                perror("malloc"); // 输出 malloc() 失败的原因。
                failed=1; // 记录严重错误。
                break; // 申请路径失败，停止当前递归循环。
            } // 结束当前代码块。
            snprintf(path,len+n+slash+1,"%s%s%s",s,slash?"/":"",name); // 把父路径、需要时的斜杠、子目录名拼接成完整路径，写入 path。
            printf("\n"); // 递归列出下一个目录前先空一行，让不同目录的输出分开。
            if(listori(path,opt)!=0) // 调用 listori() 处理子目录；这是递归调用，子目录中还有目录时会继续调用自己。
            { // 开始当前函数、循环、判断或其他代码块。
                failed=1; // 如果子目录处理失败，记录发生过错误。
            } // 结束当前代码块。
            free(path); // 子目录处理结束后释放刚才申请的路径内存。
        } // 结束当前代码块。
    } // 结束当前代码块。
    for(size_t i=0;i<count;i++) // 所有输出和递归工作结束后，遍历已保存的文件信息。
    { // 开始当前函数、循环、判断或其他代码块。
        free(files[i].name); // 释放每个文件名单独申请的内存。
    } // 结束当前代码块。
    free(files); // 释放保存所有 fileinfo 元素的数组。
    return failed||errored; // 如果发生严重错误或目录读取错误，就返回非 0；否则返回 0。
} // 结束当前代码块。
int main(int argc,char* argv[]) // 程序入口 main()；argc 是参数个数，argv 是命令行参数数组。
{ // 开始当前函数、循环、判断或其他代码块。
    setlocale(LC_ALL,""); // 设置程序使用系统当前语言环境，让中文多字节字符转换和排序按系统环境工作。
    options opt={0}; // 创建 options 选项结构体并全部初始化为 0，表示默认不启用任何选项。
    const char* path="."; // 默认要列出的路径是当前目录 .。
    for(int i=1;i<argc;i++) // 从 argv[1] 开始遍历用户输入的命令行参数，argv[0] 是程序自身名称。
    { // 开始当前函数、循环、判断或其他代码块。
        if(argv[i][0]!='-') // 判断当前参数第一个字符是否不是 -；不是 - 时就把它当作路径参数。
        { // 开始当前函数、循环、判断或其他代码块。
            path=argv[i]; // 把用户指定的路径保存到 path，后面交给 listori() 处理。
            continue; // 路径参数已经处理完，跳过本轮剩余代码，检查下一个命令行参数。
        } // 结束当前代码块。
        for(int j=1;argv[i][j]!='\0';j++) // 如果参数以 - 开头，就逐个检查后面的选项字符，因此支持 -al 这样的组合写法。
        { // 开始当前函数、循环、判断或其他代码块。
            if(argv[i][j]=='a') // 判断当前选项字符是不是 a。
            { // 开始当前函数、循环、判断或其他代码块。
                opt.show_all=1; // 打开显示隐藏文件的开关，对应 -a。
            } // 结束当前代码块。
            else if(argv[i][j]=='l') // 否则判断当前选项字符是不是 l。
            { // 开始当前函数、循环、判断或其他代码块。
                opt.long_format=1; // 打开详细列表格式开关，对应 -l。
            } // 结束当前代码块。
            else if(argv[i][j]=='R') // 否则判断当前选项字符是不是大写 R。
            { // 开始当前函数、循环、判断或其他代码块。
                opt.recursive=1; // 打开递归显示开关，对应 -R。
            } // 结束当前代码块。
            else if(argv[i][j]=='t') // 否则判断当前选项字符是不是 t。
            { // 开始当前函数、循环、判断或其他代码块。
                opt.sort_time=1; // 打开按修改时间排序的开关，对应 -t。
            } // 结束当前代码块。
            else if(argv[i][j]=='r') // 否则判断当前选项字符是不是 r。
            { // 开始当前函数、循环、判断或其他代码块。
                opt.reverse=1; // 打开反向排序开关，对应 -r。
            } // 结束当前代码块。
            else if(argv[i][j]=='i') // 否则判断当前选项字符是不是 i。
            { // 开始当前函数、循环、判断或其他代码块。
                opt.show_inode=1; // 打开显示 inode 编号的开关，对应 -i。
            } // 结束当前代码块。
            else if(argv[i][j]=='s') // 否则判断当前选项字符是不是 s。
            { // 开始当前函数、循环、判断或其他代码块。
                opt.show_blocks=1; // 打开显示磁盘块数量的开关，对应 -s。
            } // 结束当前代码块。
        } // 结束当前代码块。
    } // 结束当前代码块。
    return listori(path,&opt); // 把最终路径和选项传给目录列表函数，并将它的返回值作为整个程序的退出状态。
} // 结束当前代码块。
