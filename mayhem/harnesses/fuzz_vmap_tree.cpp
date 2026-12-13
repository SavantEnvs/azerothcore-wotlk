// vmap map tree + tile files, as the server's VMapMgr2 loads them: StaticMapTree::CanLoadMap
// (existsMap), StaticMapTree::InitMap (<map>.vmtree: BIH node tree, global model spawn), then
// StaticMapTree::LoadMapTile (<map>_YY_XX.vmtile: model spawns and their tree references), the
// line-of-sight / height / location queries the server issues on a loaded map, and the unloads.
//
// Input layout (harness framing, not part of either file format):
//   [u32 LE N][N bytes -> 000.vmtree][rest -> 000_YY_XX.vmtile]
// Inputs too short for the framing are rejected with -1.
//
// No .vmo is written: WorldModelStore caches every model it loads by spawn name for the life of
// the process and has no release call, so a model loaded for one input would be reused by later
// ones. With no .vmo on disk AcquireModelInstance fails before it inserts anything, so the store
// stays empty and each input's result depends only on that input. WorldModel::readFile is fuzzed
// by fuzz_vmap_model.
#include "IVMapMgr.h"
#include "MapTree.h"
#include "ModelIgnoreFlags.h"
#include "scratch.h"
#include <cstring>

namespace
{
constexpr uint32 kMapId = 0;
constexpr uint32 kTileX = 32, kTileY = 32;
}

extern "C" int LLVMFuzzerTestOneInput(uint8_t const* data, size_t size)
{
    if (size < 4)
        return -1;
    uint32_t treeLen;
    std::memcpy(&treeLen, data, 4);
    if (treeLen > size - 4)
        return -1;
    uint8_t const* tree = data + 4;
    uint8_t const* tile = tree + treeLen;
    size_t const tileLen = size - 4 - treeLen;

    std::string const& dir = MayhemScratchDir();
    std::string const tileName = VMAP::StaticMapTree::getTileFileName(kMapId, kTileX, kTileY);
    if (!MayhemWriteFile(dir + "000.vmtree", tree, treeLen) || !MayhemWriteFile(dir + tileName, tile, tileLen))
        return 0;

    (void)VMAP::StaticMapTree::CanLoadMap(dir, kMapId, kTileX, kTileY);

    VMAP::StaticMapTree map(kMapId, dir);
    if (!map.InitMap("000.vmtree"))
        return 0;
    (void)map.LoadMapTile(kTileX, kTileY);

    G3D::Vector3 const a(0, 0, 50), b(10, 10, 0), c(-100, 200, 5);
    (void)map.isInLineOfSight(a, b, VMAP::ModelIgnoreFlags::Nothing);
    (void)map.isInLineOfSight(b, c, VMAP::ModelIgnoreFlags::M2);
    (void)map.getHeight(a, 100.0f);
    (void)map.getHeight(c, 500.0f);
    VMAP::LocationInfo info;
    map.GetLocationInfo(a, info);
    map.UnloadMapTile(kTileX, kTileY);
    map.UnloadMap();
    return 0;
}
