/*
 * pe_loader.h - maps an original 32-bit Win32 PE image (HULKW95.EXE / HULKSET.EXE)
 * into the host process at its preferred image base so that every address matches
 * the Ghidra project, and binds its imports through a caller-supplied resolver.
 */
#ifndef PE_LOADER_H
#define PE_LOADER_H

#include <stddef.h>
#include <stdint.h>

typedef struct PeImage {
    uint8_t  *base;          /* actual mapped base */
    uint32_t  preferred;     /* OptionalHeader.ImageBase */
    uint32_t  size;          /* SizeOfImage */
    uint32_t  entry_rva;     /* AddressOfEntryPoint */
    int       relocated;     /* 1 if base != preferred (addresses no longer match Ghidra) */
} PeImage;

/* Return the host function to bind for an import, or NULL if unresolvable.
 * name == NULL means import by ordinal. */
typedef void *(*PeImportResolver)(const char *dll, const char *name, uint16_t ordinal, void *user);

/* Loads `path`. If allow_relocate is 0, failure to obtain the preferred base is an error.
 * Returns 0 on success; on failure writes a message into err. */
int pe_load(const char *path, int allow_relocate, PeImportResolver resolver, void *user,
            PeImage *out, char *err, size_t errlen);

/* Standalone data-only loader: maps ONLY non-executable data sections (.rdata, .data, .bss)
 * at their preferred VAs with PAGE_READWRITE, leaving .text (0x00400000..0x00458FFF)
 * completely unmapped (PAGE_NOACCESS). */
int pe_load_data_only(const char *path, PeImage *out, char *err, size_t errlen);

#endif
