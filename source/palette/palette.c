#include "palette.h"
#include "../video.h"

/* 00415514. The last 256 RGB triples become four-byte PALETTEENTRYs. */
int palette_from_file(Asset file, uint8_t entries[1024])
{
    if (!file.data || file.size < 768 || !entries)
        return 0;
    palette_entries(file.data + (file.size - 768), entries);
    return 1;
}

/* 00415604. Bind once, then overwrite the full palette on each call. */
int palette_update(DisplayPalette *d, const uint8_t entries[1024])
{
    if (!d->handle) {
        if (d->create(0x44, entries, &d->handle) || !d->handle ||
            d->attach(d->handle)) {
            if (d->handle)
                d->release(d->handle);
            d->handle = NULL;
            return 0;
        }
    }
    /* The original ignores the HRESULT from SetEntries. */
    d->set(d->handle, 0, 0, 256, entries);
    return 1;
}

/* 00415694. The cached entries survive a blackout. */
int palette_black(DisplayPalette *d)
{
    uint8_t black[1024] = {0};
    return palette_update(d, black);
}

/* 004156c8. The host supplies cache storage in DisplayPalette. */
int palette_load(DisplayPalette *d, Asset file)
{
    return palette_from_file(file, d->entries) && palette_update(d, d->entries);
}
