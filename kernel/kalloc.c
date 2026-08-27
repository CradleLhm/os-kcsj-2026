// Physical memory allocator, for user processes,
// kernel stacks, page-table pages,
// and pipe buffers. Allocates whole 4096-byte pages.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"

void freerange(void *pa_start, void *pa_end);

extern char end[]; // first address after kernel.
                   // defined by kernel.ld.

struct run {
  struct run *next;
};

struct {
  struct spinlock lock;
  struct run *freelist;
} kmem;

#ifdef LAB_PGTBL
// A handful of 2MB-aligned regions reserved for superpages, carved out
// of the freelist at boot and managed by superalloc()/superfree().
#define NSUPER 20
struct {
  struct spinlock lock;
  uint64 base[NSUPER];
  int inuse[NSUPER];
} supers;

void
superinit()
{
  int n = 0, i;
  struct run *prev, *r, *next;

  initlock(&supers.lock, "supers");

  // First pass: pick NSUPER 2MB-aligned pages as region bases and
  // unlink them from the freelist.
  acquire(&kmem.lock);
  prev = 0;
  for(r = kmem.freelist; r; r = next){
    next = r->next;
    if(((uint64)r % SUPERPGSIZE) == 0 && n < NSUPER){
      supers.base[n++] = (uint64)r;
      if(prev)
        prev->next = next;
      else
        kmem.freelist = next;
    } else {
      prev = r;
    }
  }
  release(&kmem.lock);

  // Second pass: unlink the remaining 511 pages of each region.
  for(i = 0; i < n; i++){
    uint64 off;
    for(off = PGSIZE; off < SUPERPGSIZE; off += PGSIZE){
      acquire(&kmem.lock);
      prev = 0;
      for(r = kmem.freelist; r; r = next){
        next = r->next;
        if((uint64)r == supers.base[i] + off){
          if(prev)
            prev->next = next;
          else
            kmem.freelist = next;
          break;
        }
        prev = r;
      }
      release(&kmem.lock);
    }
  }
  for(i = 0; i < NSUPER; i++)
    supers.inuse[i] = 0;
}

// Allocate one 2MB-aligned superpage region, or 0 if none are free.
void*
superalloc(void)
{
  int i;
  acquire(&supers.lock);
  for(i = 0; i < NSUPER; i++){
    if(supers.inuse[i] == 0 && supers.base[i] != 0){
      supers.inuse[i] = 1;
      release(&supers.lock);
      return (void*)supers.base[i];
    }
  }
  release(&supers.lock);
  return 0;
}

// Return a superpage region allocated by superalloc().
void
superfree(void *pa)
{
  int i;
  acquire(&supers.lock);
  for(i = 0; i < NSUPER; i++){
    if(supers.base[i] == (uint64)pa){
      supers.inuse[i] = 0;
      release(&supers.lock);
      return;
    }
  }
  release(&supers.lock);
  panic("superfree: invalid address");
}
#endif

void
kinit()
{
  initlock(&kmem.lock, "kmem");
  freerange(end, (void*)PHYSTOP);
#ifdef LAB_PGTBL
  superinit();
#endif
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE)
    kfree(p);
}

// Free the page of physical memory pointed at by pa,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
void
kfree(void *pa)
{
  struct run *r;

  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;

  acquire(&kmem.lock);
  r->next = kmem.freelist;
  kmem.freelist = r;
  release(&kmem.lock);
}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
void *
kalloc(void)
{
  struct run *r;

  acquire(&kmem.lock);
  r = kmem.freelist;
  if(r)
    kmem.freelist = r->next;
  release(&kmem.lock);

  if(r)
    memset((char*)r, 5, PGSIZE); // fill with junk
  return (void*)r;
}
