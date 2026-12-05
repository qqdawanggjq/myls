#define _XOPEN_SOURCE 700
#include<wchar.h>
#include<stdio.h>
#include<string.h>
#include<stdlib.h>
#include<dirent.h>
#include<sys/stat.h>
#include<fcntl.h>
#include<pwd.h>
#include<grp.h>
#include<time.h>
#include<errno.h>
#include<stdint.h>
#include<unistd.h>
#include<sys/ioctl.h>
#include<locale.h>
#include<limits.h>
typedef struct 
{
    int show_all;
    int long_format;
    int recursive;
    int sort_time;
    int reverse;
    int show_inode;
    int show_blocks;
}options;
typedef struct 
{
    char* name;
    struct stat st;
}fileinfo;
int is_compress(const char * name)
{
    const char * p=strrchr(name,'.');
    if(p==NULL)
    {
        return 0;
    }
    return (strcmp(p,".zip")==0||strcmp(p,".gz")==0
    ||strcmp(p,".tar")==0||strcmp(p,".rar")==0
    
    ||strcmp(p,".7z")==0||strcmp(p,".xz")==0
    ||strcmp(p,".bz2")==0);
}
int display_width(const char *name)//太难了
{
    int width=0;
    mbstate_t state={0};

    while(*name!='\0')
    {
        wchar_t wc;
        size_t n=mbrtowc(&wc,name,MB_CUR_MAX,&state);

        if(n==(size_t)-1||n==(size_t)-2)
        {
            width++;
            name++;
            memset(&state,0,sizeof(state));
            continue;
        }

        int w=wcwidth(wc);
        width+=(w<0?1:w);
        name+=n;
    }

    return width;
}
int cmp_name(const void * p1,const void * p2)
{
    const fileinfo * a=p1;
    const fileinfo * b=p2;
    return strcoll(a->name,b->name);
}
int cmp_time(const void * p1,const void * p2)
{
    const fileinfo * a=p1;
    const fileinfo * b=p2;
    if(a->st.st_mtim.tv_sec>b->st.st_mtim.tv_sec)
    {
        return -1;
    }
    if(a->st.st_mtim.tv_sec<b->st.st_mtim.tv_sec)
    {
        return 1;
    }
    if(a->st.st_mtim.tv_nsec>b->st.st_mtim.tv_nsec)
    {
        return -1;
    }
    if(a->st.st_mtim.tv_nsec<b->st.st_mtim.tv_nsec)
    {
        return 1;
    }
    return strcoll(a->name,b->name);
}
int cmp_path(const void * x,const void * y)
{
    const char * a=*(const char * const *)x;
    const char * b=*(const char * const *)y;
    return strcoll(a,b);
}
int listori(const char *s,options *opt)
{
    DIR*dir=opendir(s);
    if(dir==NULL)
    {
        perror(s);
        return 1;
    }
    struct dirent* entry;
    fileinfo* files=NULL;
    size_t count=0;
    size_t maxsave=0;
    int failed=0;
    int errored=0;
    for(;;)
    {
        errno=0;
        entry=readdir(dir);
        if(entry==NULL)
        {
            if(errno!=0)
            {
                perror("readdir");
                errored=1;
            }
            break;
        }
        if(!opt->show_all&&entry->d_name[0]=='.')
        {
            continue;
        }
        struct stat st;
        if((fstatat(dirfd(dir),entry->d_name,&st,AT_SYMLINK_NOFOLLOW))==-1)
        {
            perror(entry->d_name);
            errored=1;
            continue;
        }
        if(count==maxsave)
        {
            size_t newsize=((maxsave==0)?8:maxsave*2);
            fileinfo* ppp=realloc(files,newsize*sizeof(*files));
            if(ppp==NULL)
            {
                perror("realloc");
                failed=1;
                break;
            }
            files=ppp;
            maxsave=newsize;
        }
        files[count].name=malloc(strlen(entry->d_name)+1);
        if(files[count].name==NULL)
        {
            perror("malloc");
            failed=1;
            break;
        }
        strcpy(files[count].name,entry->d_name);
        files[count].st=st;
        count++;
    }
    if(!failed&&count>1)
    {
        if(opt->sort_time)
        {
            qsort(files,count,sizeof(*files),cmp_time);
        }
        else
        {
            qsort(files,count,sizeof(*files),cmp_name);
        }
    }
    if(!failed)
    {
        if(!failed&&opt->recursive)
        {
            printf("%s:\n",s);
        }
        if(opt->long_format||opt->show_blocks)
        {
            long long total=0;
            for(size_t i=0;i<count;i++)
            {
                total+=files[i].st.st_blocks;
            }
            printf("total %lld\n",(total+1)/2);
        }
        int color=isatty(STDOUT_FILENO);
        int terminal_width=80;
        if(color)
        {
            struct winsize ws;
            if(ioctl(STDOUT_FILENO,TIOCGWINSZ,&ws)==0&&ws.ws_col>0)
            {
                terminal_width=ws.ws_col;
            }
        }
        int size_width=1;
        if(opt->long_format)
        {
            for(size_t i=0;i<count;i++)
            {
                char size_buf[32];
                snprintf(size_buf,sizeof(size_buf),"%lld",(long long)files[i].st.st_size);
                int len=strlen(size_buf);
                if(len>size_width)
                {
                    size_width=len;
                }
            }
        }
        int link_width=1;
        if(opt->long_format)
        {
            for(size_t i=0;i<count;i++)
            {
                char link_buf[32];
                snprintf(link_buf,sizeof(link_buf),"%lu",(unsigned long)files[i].st.st_nlink);
                int len=strlen(link_buf);
                if(len>link_width)
                {
                    link_width=len;
                }
            }
        }
        int user_width=1;
        int group_width=1;
        if(opt->long_format)
        {
            for(size_t i=0;i<count;i++)
            {
                struct passwd * pw=getpwuid(files[i].st.st_uid);
                struct group * gr=getgrgid(files[i].st.st_gid);
                int len1;
                int len2;
                char id_buf[32];
                if(pw!=NULL)
                {
                    len1=strlen(pw->pw_name);
                }
                else
                {
                    snprintf(id_buf,sizeof(id_buf),"%lld",(long long)files[i].st.st_uid);
                    len1=strlen(id_buf);
                }
                if(gr!=NULL)
                {
                    len2=strlen(gr->gr_name);
                }
                else
                {
                    snprintf(id_buf,sizeof(id_buf),"%lld",(long long)files[i].st.st_gid);
                    len2=strlen(id_buf);
                }
                if(len1>user_width)
                {
                    user_width=len1;
                }
                if(len2>group_width)
                {
                    group_width=len2;
                }
            }
        }
        int inode_width=1;
        int block_width=1;
        for(size_t i=0;i<count;i++)
        {
            char inode_buf[32];
            char blocks_buf[32];
            if(opt->show_inode)
            {
                snprintf(inode_buf,sizeof(inode_buf),"%lu",(unsigned long)files[i].st.st_ino);
                int len=strlen(inode_buf);
                if(len>inode_width)
                {
                    inode_width=len;
                }
            }
            if(opt->show_blocks)
            {
                snprintf(blocks_buf,sizeof(blocks_buf),"%lld",((long long)files[i].st.st_blocks+1)/2);
                int len=strlen(blocks_buf);
                if(len>block_width)
                {
                    block_width=len;
                }
            }
        
        }
        if(color&&!opt->long_format)
        {
            int extra_width=0;
            if(opt->show_blocks)
            {
                extra_width+=block_width+1;
            }
            if(opt->show_inode)
            {
                extra_width+=inode_width+1;
            }
            size_t max_col=(terminal_width+3)/(extra_width+4);
            if(max_col>count)
            {
                max_col=count;
            }
            if(max_col==0)
            {
                max_col=1;
            }
            int * col_width=malloc(max_col*sizeof(*col_width));
            if(col_width==NULL)
            {
                perror("malloc");
                failed=1;
            }
            else
          {
            size_t cols=max_col;
            size_t rows=0;
            while(1)
            {
                rows=(count+cols-1)/cols;
                int total_width=3*(cols-1);
                for(int col=0;col<cols;col++)
                {
                    int name_width=1;
                    for(int row=0;row<rows;row++)
                    {
                        int num=(col*rows)+row;
                        if(num>=count)
                        {
                            continue;
                        }
                        int j=(opt->reverse ? count-1-num : num);
                        int len=display_width(files[j].name);
                        if(len>name_width)
                        {
                            name_width=len;
                        }
                    }
                    col_width[col]=name_width+extra_width;
                    total_width+=col_width[col];
                }
                if(total_width<=terminal_width||cols==1)
                {
                    break;
                }
                cols--;
            }
            for(int row=0;row<rows;row++)
            {
                for(int col=0;col<cols;col++)
                {
                    int num=col*rows+row;
                    if(num>=count)
                    {
                        continue;
                    }
                    int j=opt->reverse ? count-1-num : num;
                    struct stat st=files[j].st;
                    char * name=files[j].name;
                    int out_width=0;
                    if(opt->show_inode)
                    {
                        printf("%*lu ",inode_width,(unsigned long)st.st_ino);
                        out_width+=inode_width+1;
                    }
                    if(opt->show_blocks)
                    {
                        printf("%*lld ",block_width,((long long)st.st_blocks+1)/2);
                        out_width+=block_width+1;
                    }
                    if(S_ISDIR(st.st_mode))
                    {
                        printf("\033[1;34m");
                    }
                    else if(S_ISLNK(st.st_mode))
                    {
                        printf("\033[1;36m");
                    }
                    else if(st.st_mode&(S_IXUSR|S_IXGRP|S_IXOTH))
                    {
                        printf("\033[1;32m");
                    }
                    else if(S_ISREG(st.st_mode)&&is_compress(name))
                    {
                        printf("\033[1;31m");
                    }
                    printf("%s",name);
                    printf("\033[0m");
                    out_width+=display_width(name);
                    if(col+1<cols&&(col+1)*rows+row<count)
                    {
                        int space=col_width[col]-out_width+3;
                        printf("%*s",space,"");
                    }
                }
                printf("\n");
            }
            free(col_width);
          }
        }
        else
        {
        for(size_t i=0;i<count;i++)
        {
            size_t j=(opt->reverse ? count-1-i : i);
            struct stat st=files[j].st;
            const char * name=files[j].name;
            if(opt->show_inode)
            {
            printf("%*lu ",inode_width,(unsigned long)st.st_ino);
            }
            if(opt->show_blocks)
            {
            printf("%*lld ",block_width,((long long)st.st_blocks+1)/2);
            }
            if(opt->long_format)
            {
                if(S_ISDIR(st.st_mode))printf("d");
                else if(S_ISREG(st.st_mode))printf("-");
                else if(S_ISLNK(st.st_mode))printf("l");
                else printf("?");
                printf("%c",(st.st_mode&S_IRUSR)?'r':'-');
                printf("%c",(st.st_mode&S_IWUSR)?'w':'-');
                printf("%c",(st.st_mode&S_IXUSR)?'x':'-');
                printf("%c",(st.st_mode&S_IRGRP)?'r':'-');
                printf("%c",(st.st_mode&S_IWGRP)?'w':'-');
                printf("%c",(st.st_mode&S_IXGRP)?'x':'-');
                printf("%c",(st.st_mode&S_IROTH)?'r':'-');
                printf("%c",(st.st_mode&S_IWOTH)?'w':'-');
                printf("%c",(st.st_mode&S_IXOTH)?'x':'-');
                printf(" ");
                printf("%*lu ",link_width,(unsigned long)st.st_nlink);
                struct passwd *pw=getpwuid(st.st_uid);
                struct group *gr=getgrgid(st.st_gid);
                if(pw!=NULL)
                {
                    printf("%-*s ",user_width,pw->pw_name);
                }
                else
                {
                    printf("%-*u ",user_width,(unsigned int)st.st_uid);
                }
                if(gr!=NULL)
                {
                    printf("%-*s ",group_width,gr->gr_name);
                }
                else
                {
                    printf("%-*u ",group_width,(unsigned int)st.st_gid);
                }
                printf("%*lld ",size_width,(long long)st.st_size);
                char buf[64];
                struct tm * t=localtime(&st.st_mtime);
                if(t!=NULL)
                {
                    if(strftime(buf,sizeof(buf),"%b %e %H:%M",t)>0)
                    {
                        printf("%s ",buf);
                    }
                    else
                    {
                        printf("? ");
                    }
                }
                else
                {
                    printf("? ");
                }
            }
            if(color)
            {
                if(S_ISDIR(st.st_mode))
                {
                    printf("\033[1;34m");
                }
                else if(S_ISLNK(st.st_mode))
                {
                    printf("\033[1;36m");
                }
                else if(st.st_mode&(S_IXUSR|S_IXGRP|S_IXOTH))
                {
                    printf("\033[1;32m");
                }
                else if(S_ISREG(st.st_mode)&&is_compress(name))
                {
                    printf("\033[1;31m");
                }
            }
            printf("%s",name);
            if(color)
            {
                printf("\033[0m");
            }
            if(opt->long_format&&S_ISLNK(st.st_mode))
            {
                char aim[PATH_MAX+1];
                ssize_t num=readlinkat(dirfd(dir),name,aim,sizeof(aim)-1);
                if(num==-1)
                {
                    perror(name);
                    errored=1;
                }
                else
                {
                    aim[num]='\0';
                    printf(" -> %s",aim);
                }
            }
            printf("\n");
        }
        }
    }
    if(closedir(dir)==-1)
    {
        perror(s);
        failed=1;
    }
    if(!failed&&opt->recursive)
    {
        for(size_t i=0;i<count;i++)
        {
            size_t j=(opt->reverse? count-1-i : i);
            const char * name=files[j].name;
            if(!S_ISDIR(files[j].st.st_mode))
            {
                continue;
            }
            if((strcmp(name,"."))==0||(strcmp(name,".."))==0)
            {
                continue;
            }
            size_t len=strlen(s);
            size_t n=strlen(name);
            size_t slash=(s[len-1]!='/');
            if(n>SIZE_MAX-slash-1||len>SIZE_MAX-slash-n-1)
            {
                fprintf(stderr,"path too long\n");
                failed=1;
                break;
            }
            char * path=malloc(len+n+slash+1);
            if(path==NULL)
            {
                perror("malloc");
                failed=1;
                break;
            }
            snprintf(path,len+n+slash+1,"%s%s%s",s,slash?"/":"",name);
            printf("\n");
            if(listori(path,opt)!=0)
            {
                failed=1;
            }
            free(path);
        }
    }
    for(size_t i=0;i<count;i++)
    {
        free(files[i].name);
    }
    free(files);
    return failed||errored;
}
int main(int argc,char* argv[])
{
    setlocale(LC_ALL,"");
    options opt={0};
    const char * paths[argc];
    int path_count =0;
    for(int i=1;i<argc;i++)
    {
        if(argv[i][0]!='-')
        {
            paths[path_count++]=argv[i];
            continue;
        }
        for(int j=1;argv[i][j]!='\0';j++)
        {
            if(argv[i][j]=='a')
            {
                opt.show_all=1;
            }
            else if(argv[i][j]=='l')
            {
                opt.long_format=1;
            }
            else if(argv[i][j]=='R')
            {
                opt.recursive=1;
            }
            else if(argv[i][j]=='t')
            {
                opt.sort_time=1;
            }
            else if(argv[i][j]=='r')
            {
                opt.reverse=1;
            }
            else if(argv[i][j]=='i')
            {
                opt.show_inode=1;
            }
            else if(argv[i][j]=='s')
            {
                opt.show_blocks=1;
            }
        }
    }
    if(path_count==0)
    {
        return listori(".",&opt);
    }
    if(path_count>1)
    {
        qsort(paths,path_count,sizeof(*paths),cmp_path);
    }
    int failed=0;
    for(int i=0;i<path_count;i++)
    {
        int j=opt.reverse ? path_count-1-i : i;
        if(i>0)
        {
            printf("\n");
        }
        if(path_count>1&&!opt.recursive)
        {
            printf("%s:\n",paths[j]);
        }
        if(listori(paths[j],&opt)!=0)
        {
            failed=1;
        }
    }
    return failed;
}
