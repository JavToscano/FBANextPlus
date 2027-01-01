// The byte swaps src/burner/xbox/burn_endian.h takes from the XDK, as GCC builtins.
#pragma once
#define _byteswap_ushort __builtin_bswap16
#define _byteswap_ulong __builtin_bswap32
#define _byteswap_uint64 __builtin_bswap64
