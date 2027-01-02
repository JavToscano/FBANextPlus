// Mozilla's certificates, as mbedtls-xenon ships them. CACERT_FILE is their path.
__asm__(
	".section .rodata\n"
	".globl cacert_data\n"
	".globl cacert_end\n"
	"cacert_data:\n"
	".incbin \"" CACERT_FILE "\"\n"
	"cacert_end:\n"
	".byte 0\n"
	".previous\n");
