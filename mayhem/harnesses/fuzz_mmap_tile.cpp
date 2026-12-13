// Movement maps (mmaps/<map>.mmap + mmaps/<map><x><y>.mmtile), as the server's MMapMgr loads
// them for pathfinding: MMapMgr::LoadNavMesh (dtNavMeshParams) and MMapMgr::LoadTile
// (MmapTileHeader checks, then dtNavMesh::addTile on the tile data), then a nearest-poly query.
// The first sizeof(dtNavMeshParams) bytes are the .mmap file, the rest is the .mmtile.
// MMapMgr resolves files under the DataDir option, default "."; the harness works in its own
// scratch directory so "." is that directory.
#include "MMapMgr.h"
#include "DetourNavMesh.h"
#include "DetourNavMeshQuery.h"
#include "scratch.h"
#include <cerrno>
#include <sys/stat.h>

extern "C" int LLVMFuzzerTestOneInput(uint8_t const* data, size_t size)
{
    static bool const ready = [] {
        std::string const& dir = MayhemScratchDir();
        if (chdir(dir.c_str()) != 0 || (mkdir("mmaps", 0700) != 0 && errno != EEXIST))
            abort();
        return true;
    }();
    (void)ready;

    size_t const paramSize = sizeof(dtNavMeshParams);
    size_t const split = size < paramSize ? size : paramSize;
    if (!MayhemWriteFile("mmaps/000.mmap", data, split) ||
        !MayhemWriteFile("mmaps/0000000.mmtile", data + split, size - split))
        return 0;

    std::shared_ptr<dtNavMesh> navMesh = MMAP::MMapMgr::LoadNavMesh(0);
    if (!navMesh)
        return 0;
    if (!MMAP::MMapMgr::LoadTile(navMesh.get(), 0, 0, 0))
        return 0;

    MMAP::ManagedNavMeshQuery query = MMAP::MMapMgr::CreateNavMeshQuery(navMesh.get());
    if (!query)
        return 0;
    dtQueryFilter filter;
    float const center[3] = { 0.0f, 0.0f, 0.0f };
    float const extents[3] = { 1000.0f, 1000.0f, 1000.0f };
    dtPolyRef ref = 0;
    float nearest[3];
    query->findNearestPoly(center, extents, &filter, &ref, nearest);
    return 0;
}
