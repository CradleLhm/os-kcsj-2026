#include "kernel/types.h"
#include "user/user.h"
#include "kernel/fcntl.h"

// Print every number in the input that is a multiple of 5 or 6.
// A number is a maximal run of decimal digits; any other character
// separates numbers, so "18-4" holds 18 and 4, and "06" holds 6.

static void
emit(int num)
{
  if(num % 5 == 0 || num % 6 == 0)
    printf("%d\n", num);
}

static void
sixfive(int fd)
{
  char buf[512];
  int n, i;
  int num = 0;
  int indigit = 0;

  while((n = read(fd, buf, sizeof(buf))) > 0){
    for(i = 0; i < n; i++){
      if(buf[i] >= '0' && buf[i] <= '9'){
        num = num * 10 + (buf[i] - '0');
        indigit = 1;
      } else if(indigit){
        emit(num);
        num = 0;
        indigit = 0;
      }
    }
  }
  // A number ending at end-of-file has no separator after it.
  if(indigit)
    emit(num);
}

int
main(int argc, char *argv[])
{
  int i, fd;

  if(argc < 2){
    fprintf(2, "usage: sixfive file...\n");
    exit(1);
  }

  for(i = 1; i < argc; i++){
    if((fd = open(argv[i], O_RDONLY)) < 0){
      fprintf(2, "sixfive: cannot open %s\n", argv[i]);
      exit(1);
    }
    sixfive(fd);
    close(fd);
  }
  exit(0);
}
