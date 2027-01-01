// Guarded memory: going outside it stops the game there and then, instead of spoiling something else.
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include "burnint.h"
#include "memory.h"

enum {
	PAGE = 0x10000,	// at least the system's
	MAX_BLOCKS = 8192,
};

struct Block {
	char *pages;
	size_t pages_size;
	char *start;
	size_t size;
};

static Block blocks[MAX_BLOCKS];
static int block_count;
static bool guarding;

UINT8 *real_malloc(INT32 size) __asm__("__real__Z10BurnMalloci");
UINT8 *wrap_malloc(INT32 size) __asm__("__wrap__Z10BurnMalloci");
void real_free(void *block) __asm__("__real__Z9_BurnFreePv");
void wrap_free(void *block) __asm__("__wrap__Z9_BurnFreePv");
extern "C" void *__real_realloc(void *block, size_t size);

char *guarded_memory(size_t size)
{
	if (block_count == MAX_BLOCKS)
		return NULL;
	const size_t room = (size + PAGE - 1) / PAGE * PAGE;
	Block &block = blocks[block_count];
	block.pages_size = room + 2 * PAGE;
	block.pages = (char *)mmap(NULL, block.pages_size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (block.pages == MAP_FAILED)
		return NULL;
	if (room)
		mprotect(block.pages + PAGE, room, PROT_READ | PROT_WRITE);
	// Aligned as malloc's, so up to 7 bytes past the end go unnoticed.
	block.start = block.pages + PAGE + ((room - size) & ~(size_t)7);
	block.size = size;
	block_count++;
	return block.start;
}

void guard_blocks()
{
	guarding = true;
}

static Block *find_block(const void *start)
{
	for (int i = block_count - 1; i >= 0; i--) {
		if (blocks[i].start == start)
			return &blocks[i];
	}
	return NULL;
}

void describe_address(const char *address, char *text, size_t size)
{
	text[0] = '\0';
	for (int i = 0; i < block_count; i++) {
		const Block &block = blocks[i];
		if (address >= block.pages && address < block.pages + block.pages_size)
			snprintf(text, size, " block=%lu offset=%ld", (unsigned long)block.size, (long)(address - block.start));
	}
}

UINT8 *wrap_malloc(INT32 size)
{
	if (!guarding)
		return real_malloc(size);
	return size < 0 ? NULL : (UINT8 *)guarded_memory(size);
}

void wrap_free(void *start)
{
	Block *block = guarding && start ? find_block(start) : NULL;
	if (block)
		mprotect(block->pages, block->pages_size, PROT_NONE);
	else
		real_free(start);
}

// Some drivers call it on BurnMalloc blocks.
extern "C" void *__wrap_realloc(void *start, size_t size)
{
	Block *block = guarding && start ? find_block(start) : NULL;
	if (!block)
		return __real_realloc(start, size);
	const size_t kept = block->size < size ? block->size : size;
	char *moved = guarded_memory(size);
	if (moved) {
		memcpy(moved, start, kept);
		wrap_free(start);
	}
	return moved;
}
