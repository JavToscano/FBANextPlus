// The fonts make_skin.py baked, as it is. SKIN_FILE is its path.
__asm__(
	".section .rodata\n"
	".balign 4\n"
	".globl skin_data\n"
	"skin_data:\n"
	".incbin \"" SKIN_FILE "\"\n"
	".balign 4\n"
	".previous\n");
