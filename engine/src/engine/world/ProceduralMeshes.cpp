#include "engine/world/ProceduralMeshes.hpp"

#include "engine/world/meshes/MeshBuilder.hpp"

namespace ocean {

MeshData buildPropMesh(PropKind kind, int lod) {
    MeshData mesh;
    MeshBuilder b(mesh, 0xC0FFEEu + static_cast<uint32_t>(kind) * 7919u);
    propDef(kind).build(b, lod);
    b.finish();
    return mesh;
}

} // namespace ocean
