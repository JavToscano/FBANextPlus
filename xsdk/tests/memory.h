#ifndef FBA_TESTS_MEMORY_H
#define FBA_TESTS_MEMORY_H

#include <stddef.h>

// Memory that ends where a page that can't be touched starts.
char *guarded_memory(size_t size);
// From here on, each BurnMalloc block is guarded memory, and freed ones can't be touched either.
void guard_blocks();
// Writes which guarded memory an address is in or beside, as " block=<size> offset=<from its start>". Empty if none.
void describe_address(const char *address, char *text, size_t size);

#endif
