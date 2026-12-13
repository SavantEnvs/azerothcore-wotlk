// vmap model files (.vmo), loaded by the server's VMapMgr2 / WorldModel store:
// WorldModel::readFile -> GroupModel/WmoLiquid/BIH readFromFile, then the collision queries the
// server runs against a loaded model.
#include "WorldModel.h"
#include "MapTree.h"
#include "ModelIgnoreFlags.h"
#include "G3D/Ray.h"
#include "scratch.h"

extern "C" int LLVMFuzzerTestOneInput(uint8_t const* data, size_t size)
{
    std::string path = MayhemScratchDir() + "input.vmo";
    if (!MayhemWriteFile(path, data, size))
        return 0;

    VMAP::WorldModel model;
    if (!model.readFile(path))
        return 0;

    G3D::Vector3 const points[] = { {0, 0, 0}, {1, 1, 100}, {-50, 25, 10}, {1000, -1000, 0} };
    G3D::Vector3 const down(0, 0, -1);
    for (G3D::Vector3 const& p : points)
    {
        float dist = 1000.0f;
        VMAP::GroupLocationInfo info;
        model.GetLocationInfo(p, down, dist, info);
        dist = 1000.0f;
        model.IntersectRay(G3D::Ray::fromOriginAndDirection(p, down), dist, false, VMAP::ModelIgnoreFlags::Nothing);
        dist = 1000.0f;
        model.IntersectRay(G3D::Ray::fromOriginAndDirection(p, G3D::Vector3(1, 0, 0)), dist, true, VMAP::ModelIgnoreFlags::M2);
    }
    return 0;
}
