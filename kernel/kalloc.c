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

// Per-physical-page reference counts: how many user page tables
// currently map the page.  Indexed by (pa - KERNBASE) / PGSIZE.
struct {
  struct spinlock lock;
  int count[(PHYSTOP - KERNBASE) / PGSIZE];
} refs;

// Number of page-table references to the physical page pa.
int
krefcnt(void *pa)
{
  int n;
  acquire(&refs.lock);
  n = refs.count[((uint64)pa - KERNBASE) / PGSIZE];
  release(&refs.lock);
  return n;
}

// Add one reference (a fork() sharing the page).
void
kincref(void *pa)
{
  acquire(&refs.lock);
  refs.count[((uint64)pa - KERNBASE) / PGSIZE]++;
  release(&refs.lock);
}

void
kinit()
{
  initlock(&kmem.lock, "kmem");
  freerange(end, (void*)PHYSTOP);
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

  // If other page tables still reference this page, just drop one
  // reference; the page stays in use and its contents stay intact.
  acquire(&refs.lock);
  if(refs.count[((uint64)pa - KERNBASE) / PGSIZE] > 1){
    refs.count[((uint64)pa - KERNBASE) / PGSIZE]--;
    release(&refs.lock);
    return;
  }
  refs.count[((uint64)pa - KERNBASE) / PGSIZE] = 0;
  release(&refs.lock);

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

  if(r){
    memset((char*)r, 5, PGSIZE); // fill with junk
    acquire(&refs.lock);
    refs.count[((uint64)r - KERNBASE) / PGSIZE] = 1;
    release(&refs.lock);
  }
  return (void*)r;
}
