// Per-process scratch directory under $TMPDIR (default /tmp). The loaders under test take
// paths (fopen), so each input is written to a file here; the file is rewritten every input.
#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <string>
#include <unistd.h>

static std::string const& MayhemScratchDir()
{
    static std::string dir = [] {
        char const* t = getenv("TMPDIR");
        std::string tmpl = std::string(t && *t ? t : "/tmp") + "/acfuzz.XXXXXX";
        if (!mkdtemp(tmpl.data()))
            abort();
        return tmpl + "/";
    }();
    return dir;
}

static bool MayhemWriteFile(std::string const& path, uint8_t const* data, size_t size)
{
    FILE* f = fopen(path.c_str(), "wb");
    if (!f)
        return false;
    bool ok = size == 0 || fwrite(data, 1, size, f) == size;
    fclose(f);
    return ok;
}
