#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fs.h"
#include "kernel/fcntl.h"
#include "kernel/param.h"

// find path name [-exec cmd arg...]
//
// Print every file named `name` in the tree rooted at `path`.
// With -exec, run `cmd arg... <found path>` for each match instead
// of printing it.

static char *execargv[MAXARG];
static int nexecargs;          // 0 when -exec was not given

// Return the last component of path, i.e. what to compare against `name`.
static char*
basename(char *path)
{
  char *p;

  for(p = path + strlen(path); p >= path && *p != '/'; p--)
    ;
  return p + 1;
}

static void
found(char *path)
{
  int pid;

  if(nexecargs == 0){
    printf("%s\n", path);
    return;
  }

  // Append the match as the final argument, then run the command.
  execargv[nexecargs] = path;
  execargv[nexecargs + 1] = 0;

  if((pid = fork()) < 0){
    fprintf(2, "find: fork failed\n");
    exit(1);
  }
  if(pid == 0){
    exec(execargv[0], execargv);
    fprintf(2, "find: exec %s failed\n", execargv[0]);
    exit(1);
  }
  wait(0);
}

static void
find(char *path, char *name)
{
  char buf[512], *p;
  int fd;
  struct dirent de;
  struct stat st;

  if((fd = open(path, O_RDONLY)) < 0){
    fprintf(2, "find: cannot open %s\n", path);
    return;
  }

  if(fstat(fd, &st) < 0){
    fprintf(2, "find: cannot stat %s\n", path);
    close(fd);
    return;
  }

  switch(st.type){
  case T_DEVICE:
  case T_FILE:
    if(strcmp(basename(path), name) == 0)
      found(path);
    break;

  case T_DIR:
    if(strlen(path) + 1 + DIRSIZ + 1 > sizeof buf){
      fprintf(2, "find: path too long\n");
      break;
    }
    strcpy(buf, path);
    p = buf + strlen(buf);
    *p++ = '/';
    while(read(fd, &de, sizeof(de)) == sizeof(de)){
      if(de.inum == 0)
        continue;
      // Do not recurse into "." or "..".
      if(strcmp(de.name, ".") == 0 || strcmp(de.name, "..") == 0)
        continue;
      memmove(p, de.name, DIRSIZ);
      p[DIRSIZ] = 0;
      find(buf, name);
    }
    break;
  }
  close(fd);
}

int
main(int argc, char *argv[])
{
  int i;

  if(argc < 3){
    fprintf(2, "usage: find path name [-exec cmd arg...]\n");
    exit(1);
  }

  for(i = 3; i < argc; i++){
    if(strcmp(argv[i], "-exec") == 0){
      // Everything after -exec is the command and its leading arguments;
      // reserve two slots for the matched path and the terminating null.
      for(i++; i < argc; i++){
        if(nexecargs >= MAXARG - 2){
          fprintf(2, "find: too many arguments to -exec\n");
          exit(1);
        }
        execargv[nexecargs++] = argv[i];
      }
      if(nexecargs == 0){
        fprintf(2, "find: -exec needs a command\n");
        exit(1);
      }
      break;
    }
  }

  find(argv[1], argv[2]);
  exit(0);
}
