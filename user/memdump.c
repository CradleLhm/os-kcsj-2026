#include "kernel/types.h"
#include "user/user.h"
#include "kernel/fcntl.h"

void memdump(char *fmt, char *data);

int
main(int argc, char *argv[])
{
  if(argc == 1){
    printf("Example 1:\n");
    int a[2] = { 61810, 2025 };
    memdump("ii", (char*) a);
    
    printf("Example 2:\n");
    memdump("S", "a string");
    
    printf("Example 3:\n");
    char *s = "another";
    memdump("s", (char *) &s);

    struct sss {
      char *ptr;
      int num1;
      short num2;
      char byte;
      char bytes[8];
    } example;
    
    example.ptr = "hello";
    example.num1 = 1819438967;
    example.num2 = 100;
    example.byte = 'z';
    strcpy(example.bytes, "xyzzy");
    
    printf("Example 4:\n");
    memdump("pihcS", (char*) &example);
    
    printf("Example 5:\n");
    memdump("sccccc", (char*) &example);
  } else if(argc == 2){
    // format in argv[1], up to 512 bytes of data from standard input.
    char data[512];
    int n = 0;
    memset(data, '\0', sizeof(data));
    while(n < sizeof(data)){
      int nn = read(0, data + n, sizeof(data) - n);
      if(nn <= 0)
        break;
      n += nn;
    }
    memdump(argv[1], data);
  } else {
    printf("Usage: memdump [format]\n");
    exit(1);
  }
  exit(0);
}

// Print the bytes at `data` as described by `fmt`, one value per line:
//   i  4-byte int, in decimal
//   h  2-byte short, in decimal
//   c  1-byte character
//   p  8-byte pointer, in hex
//   s  8-byte pointer to a string; the string is printed
//   S  a string stored inline; advances past its terminating null
void
memdump(char *fmt, char *data)
{
  char *p = data;
  int i;

  for(i = 0; fmt[i]; i++){
    switch(fmt[i]){
    case 'i':
      printf("%d\n", *(int*)p);
      p += sizeof(int);
      break;
    case 'h':
      printf("%d\n", *(short*)p);
      p += sizeof(short);
      break;
    case 'c':
      printf("%c\n", *p);
      p += sizeof(char);
      break;
    case 'p':
      // %x truncates to 32 bits, which is what the examples expect.
      printf("%x\n", (uint32)*(uint64*)p);
      p += sizeof(uint64);
      break;
    case 's':
      printf("%s\n", *(char**)p);
      p += sizeof(char*);
      break;
    case 'S':
      printf("%s\n", p);
      p += strlen(p) + 1;
      break;
    default:
      fprintf(2, "memdump: unknown format character '%c'\n", fmt[i]);
      exit(1);
    }
  }
}
