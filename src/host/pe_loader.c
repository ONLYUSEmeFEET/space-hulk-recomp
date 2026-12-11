/*
 * pe_loader.c - see pe_loader.h.
 */
#include "host/pe_loader.h"
#include "host/hostlog.h"

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *read_whole_file(const char *path, size_t *out_len) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    fseek(fp, 0, SEEK_END);
    long len = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (len <= 0) {
        fclose(fp);
        return NULL;
    }
    uint8_t *buf = (uint8_t *)malloc((size_t)len);
    if (buf && fread(buf, 1, (size_t)len, fp) != (size_t)len) {
        free(buf);
        buf = NULL;
    }
    fclose(fp);
    *out_len = (size_t)len;
    return buf;
}

static int apply_relocations(uint8_t *base, const IMAGE_NT_HEADERS32 *nt, int32_t delta) {
    const IMAGE_DATA_DIRECTORY *dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    if (delta == 0) return 0;
    if (dir->VirtualAddress == 0 || dir->Size == 0) return -1;
    uint8_t *p = base + dir->VirtualAddress;
    uint8_t *end = p + dir->Size;
    while (p < end) {
        IMAGE_BASE_RELOCATION *blk = (IMAGE_BASE_RELOCATION *)p;
        if (blk->SizeOfBlock < sizeof(*blk)) break;
        uint32_t count = (blk->SizeOfBlock - sizeof(*blk)) / 2u;
        uint16_t *ent = (uint16_t *)(blk + 1);
        for (uint32_t i = 0; i < count; ++i) {
            uint16_t type = ent[i] >> 12;
            uint16_t off = ent[i] & 0x0FFF;
            if (type == IMAGE_REL_BASED_HIGHLOW) {
                uint32_t *slot = (uint32_t *)(base + blk->VirtualAddress + off);
                *slot += (uint32_t)delta;
            } else if (type != IMAGE_REL_BASED_ABSOLUTE) {
                return -2;
            }
        }
        p += blk->SizeOfBlock;
    }
    return 0;
}

static int bind_imports(uint8_t *base, const IMAGE_NT_HEADERS32 *nt, PeImportResolver resolver,
                        void *user, char *err, size_t errlen) {
    const IMAGE_DATA_DIRECTORY *dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (dir->VirtualAddress == 0) return 0;
    int unresolved = 0;
    size_t used = 0;
    if (err && errlen) err[0] = '\0';
    for (IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir->VirtualAddress);
         d->Name != 0; ++d) {
        const char *dll = (const char *)(base + d->Name);
        uint32_t lookup_rva = d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk;
        uint32_t *lookup = (uint32_t *)(base + lookup_rva);
        uint32_t *iat = (uint32_t *)(base + d->FirstThunk);
        for (int i = 0; lookup[i] != 0; ++i) {
            const char *name = NULL;
            uint16_t ordinal = 0;
            if (lookup[i] & IMAGE_ORDINAL_FLAG32) {
                ordinal = (uint16_t)(lookup[i] & 0xFFFF);
            } else {
                const IMAGE_IMPORT_BY_NAME *ibn = (const IMAGE_IMPORT_BY_NAME *)(base + lookup[i]);
                name = (const char *)ibn->Name;
            }
            void *fn = resolver(dll, name, ordinal, user);
            if (!fn) {
                ++unresolved;
                if (err && used < errlen) {
                    int n = name ? snprintf(err + used, errlen - used, "%s!%s ", dll, name)
                                 : snprintf(err + used, errlen - used, "%s!#%u ", dll, ordinal);
                    if (n > 0) used += (size_t)n;
                }
                continue;
            }
            iat[i] = (uint32_t)(uintptr_t)fn;
        }
    }
    return unresolved ? -1 : 0;
}

int pe_load(const char *path, int allow_relocate, PeImportResolver resolver, void *user,
            PeImage *out, char *err, size_t errlen) {
    size_t flen = 0;
    uint8_t *file = read_whole_file(path, &flen);
    memset(out, 0, sizeof(*out));
    if (!file) {
        snprintf(err, errlen, "cannot read %s", path);
        return -1;
    }
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)file;
    if (flen < sizeof(*dos) || dos->e_magic != IMAGE_DOS_SIGNATURE ||
        (size_t)dos->e_lfanew + sizeof(IMAGE_NT_HEADERS32) > flen) {
        snprintf(err, errlen, "%s: not an MZ executable", path);
        free(file);
        return -1;
    }
    const IMAGE_NT_HEADERS32 *nt = (const IMAGE_NT_HEADERS32 *)(file + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.Machine != IMAGE_FILE_MACHINE_I386 ||
        nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC) {
        snprintf(err, errlen, "%s: not a PE32 i386 image", path);
        free(file);
        return -1;
    }
    if (nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_TLS].VirtualAddress != 0) {
        snprintf(err, errlen, "%s: static TLS directory not supported", path);
        free(file);
        return -1;
    }

    uint32_t pref = nt->OptionalHeader.ImageBase;
    uint32_t size = nt->OptionalHeader.SizeOfImage;
    /* The host normally pre-reserves the guest range at startup (see main.c); commit inside it. */
    uint8_t *base = (uint8_t *)VirtualAlloc((void *)(uintptr_t)pref, size, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!base) {
        base = (uint8_t *)VirtualAlloc((void *)(uintptr_t)pref, size, MEM_RESERVE | MEM_COMMIT,
                                       PAGE_EXECUTE_READWRITE);
    }
    if (!base) {
        MEMORY_BASIC_INFORMATION mbi;
        for (uintptr_t a = pref; a < pref + size; a = (uintptr_t)mbi.BaseAddress + mbi.RegionSize) {
            if (!VirtualQuery((void *)a, &mbi, sizeof(mbi))) break;
            char owner[MAX_PATH] = "";
            if (mbi.Type == MEM_IMAGE) GetModuleFileNameA((HMODULE)mbi.AllocationBase, owner, MAX_PATH);
            hl_log("pe: conflict region base=%p alloc=%p size=0x%lX state=0x%lX type=0x%lX %s", mbi.BaseAddress,
                   mbi.AllocationBase, (unsigned long)mbi.RegionSize, (unsigned long)mbi.State,
                   (unsigned long)mbi.Type, owner);
        }
        if (!allow_relocate) {
            snprintf(err, errlen, "%s: preferred base 0x%08X unavailable (err %lu)", path, pref,
                     (unsigned long)GetLastError());
            free(file);
            return -1;
        }
        base = (uint8_t *)VirtualAlloc(NULL, size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (!base) {
            snprintf(err, errlen, "%s: VirtualAlloc(%u) failed", path, size);
            free(file);
            return -1;
        }
    }

    memcpy(base, file, nt->OptionalHeader.SizeOfHeaders);
    const IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        uint32_t raw = sec[i].SizeOfRawData;
        if (sec[i].VirtualAddress + raw > size) raw = size - sec[i].VirtualAddress;
        if (sec[i].PointerToRawData + raw > flen) raw = (uint32_t)(flen - sec[i].PointerToRawData);
        if (raw) memcpy(base + sec[i].VirtualAddress, file + sec[i].PointerToRawData, raw);
        hl_log("pe: section %-8.8s va=0x%08X vsize=0x%05X raw=0x%05X", (const char *)sec[i].Name,
               (unsigned)(pref + sec[i].VirtualAddress), (unsigned)sec[i].Misc.VirtualSize, (unsigned)raw);
    }
    const IMAGE_NT_HEADERS32 *mnt = (const IMAGE_NT_HEADERS32 *)(base + dos->e_lfanew);
    free(file);

    int32_t delta = (int32_t)((uint32_t)(uintptr_t)base - pref);
    if (delta != 0 && apply_relocations(base, mnt, delta) != 0) {
        snprintf(err, errlen, "%s: relocation failed", path);
        VirtualFree(base, 0, MEM_RELEASE);
        return -1;
    }
    char ierr[1024];
    if (bind_imports(base, mnt, resolver, user, ierr, sizeof(ierr)) != 0) {
        snprintf(err, errlen, "%s: unresolved imports: %s", path, ierr);
        VirtualFree(base, 0, MEM_RELEASE);
        return -1;
    }
    /* Make the in-memory headers report the actual base (for code that parses its own headers). */
    ((IMAGE_NT_HEADERS32 *)mnt)->OptionalHeader.ImageBase = (uint32_t)(uintptr_t)base;

    out->base = base;
    out->preferred = pref;
    out->size = size;
    out->entry_rva = mnt->OptionalHeader.AddressOfEntryPoint;
    out->relocated = (delta != 0);
    FlushInstructionCache(GetCurrentProcess(), base, size);
    return 0;
}

int pe_load_data_only(const char *path, PeImage *out, char *err, size_t errlen) {
    size_t flen = 0;
    uint8_t *file = read_whole_file(path, &flen);
    memset(out, 0, sizeof(*out));
    if (!file) {
        snprintf(err, errlen, "cannot read %s", path);
        return -1;
    }
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)file;
    if (flen < sizeof(*dos) || dos->e_magic != IMAGE_DOS_SIGNATURE ||
        (size_t)dos->e_lfanew + sizeof(IMAGE_NT_HEADERS32) > flen) {
        snprintf(err, errlen, "%s: not an MZ executable", path);
        free(file);
        return -1;
    }
    const IMAGE_NT_HEADERS32 *nt = (const IMAGE_NT_HEADERS32 *)(file + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.Machine != IMAGE_FILE_MACHINE_I386 ||
        nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC) {
        snprintf(err, errlen, "%s: not a PE32 i386 image", path);
        free(file);
        return -1;
    }

    uint32_t pref = nt->OptionalHeader.ImageBase;
    uint32_t size = nt->OptionalHeader.SizeOfImage;
    const IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        if ((sec[i].Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0 || sec[i].VirtualAddress < 0x59000u) {
            hl_log("pe(data-only): SKIP executable section %-8.8s va=0x%08X (PAGE_NOACCESS)",
                   (const char *)sec[i].Name, (unsigned)(pref + sec[i].VirtualAddress));
            continue;
        }
        uint32_t vsize = sec[i].Misc.VirtualSize ? sec[i].Misc.VirtualSize : sec[i].SizeOfRawData;
        uint32_t va = pref + sec[i].VirtualAddress;
        void *p = VirtualAlloc((void *)(uintptr_t)va, vsize, MEM_COMMIT, PAGE_READWRITE);
        if (!p) {
            p = VirtualAlloc((void *)(uintptr_t)va, vsize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        }
        if (!p) {
            snprintf(err, errlen, "%s: VirtualAlloc(0x%08X, 0x%X) failed (err %lu)", path, va, vsize,
                     (unsigned long)GetLastError());
            free(file);
            return -1;
        }
        uint32_t raw = sec[i].SizeOfRawData;
        if (sec[i].VirtualAddress + raw > size) raw = size - sec[i].VirtualAddress;
        if (sec[i].PointerToRawData + raw > flen) raw = (uint32_t)(flen - sec[i].PointerToRawData);
        if (raw) memcpy(p, file + sec[i].PointerToRawData, raw);
        hl_log("pe(data-only): section %-8.8s va=0x%08X vsize=0x%05X raw=0x%05X (RW, non-exec)",
               (const char *)sec[i].Name, (unsigned)va, (unsigned)vsize, (unsigned)raw);
    }
    free(file);

    out->base = (uint8_t *)(uintptr_t)pref;
    out->preferred = pref;
    out->size = size;
    out->entry_rva = 0;
    out->relocated = 0;
    return 0;
}
