#include "cg/io/ObjLoader.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cg {

namespace {

struct ObjFaceVertex {
    int v{0};
    int vt{0};
    int vn{0};
};

int resolveObjIndex(int rawIdx, std::size_t count) {
    if (rawIdx > 0) {
        return rawIdx - 1;
    }
    if (rawIdx < 0) {
        return static_cast<int>(count) + rawIdx;
    }
    return -1;
}

ObjFaceVertex parseObjFaceToken(const std::string& token) {
    ObjFaceVertex out;
    const std::size_t firstSlash = token.find('/');
    if (firstSlash == std::string::npos) {
        out.v = std::stoi(token);
        return out;
    }

    out.v = std::stoi(token.substr(0, firstSlash));
    const std::size_t secondSlash = token.find('/', firstSlash + 1);

    if (secondSlash == std::string::npos) {
        const std::string vtStr = token.substr(firstSlash + 1);
        if (!vtStr.empty()) {
            out.vt = std::stoi(vtStr);
        }
        return out;
    }

    const std::string vtStr = token.substr(firstSlash + 1, secondSlash - firstSlash - 1);
    const std::string vnStr = token.substr(secondSlash + 1);
    if (!vtStr.empty()) {
        out.vt = std::stoi(vtStr);
    }
    if (!vnStr.empty()) {
        out.vn = std::stoi(vnStr);
    }
    return out;
}

void normalizeVertices(std::vector<Point3>& vertices, bool normalizeScale, bool centerOnBase) {
    if (vertices.empty() || (!normalizeScale && !centerOnBase)) {
        return;
    }

    Point3 minPt = vertices[0];
    Point3 maxPt = vertices[0];
    for (const Point3& v : vertices) {
        minPt.x = std::min(minPt.x, v.x);
        minPt.y = std::min(minPt.y, v.y);
        minPt.z = std::min(minPt.z, v.z);
        maxPt.x = std::max(maxPt.x, v.x);
        maxPt.y = std::max(maxPt.y, v.y);
        maxPt.z = std::max(maxPt.z, v.z);
    }

    const double maxSpan = std::max({maxPt.x - minPt.x, maxPt.y - minPt.y, maxPt.z - minPt.z, 1e-9});
    const double scale   = normalizeScale ? (1.0 / maxSpan) : 1.0;

    const double offsetX = centerOnBase ? 0.5 * (minPt.x + maxPt.x) : 0.0;
    const double offsetY = centerOnBase ? minPt.y : 0.0;
    const double offsetZ = centerOnBase ? 0.5 * (minPt.z + maxPt.z) : 0.0;

    for (Point3& v : vertices) {
        v.x = (v.x - offsetX) * scale;
        v.y = (v.y - offsetY) * scale;
        v.z = (v.z - offsetZ) * scale;
    }
}

} // namespace

Mesh ObjLoader::load(uint32_t id,
                     std::string name,
                     std::shared_ptr<const Material> material,
                     const std::string& filePath,
                     Transform transform,
                     const ObjLoadOptions& options) {
    std::ifstream file(filePath);
    if (!file.is_open()) {
        throw std::runtime_error("ObjLoader::load: nao foi possivel abrir o arquivo: " + filePath);
    }

    std::vector<Point3>                vertices;
    std::vector<Vec3>                  normals;
    std::vector<Mesh::UV>              uvs;
    std::vector<Mesh::TriangleIndices> triangles;

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') {
            continue;
        }

        std::istringstream iss(line);
        std::string prefix;
        iss >> prefix;

        if (prefix == "v") {
            double x = 0.0, y = 0.0, z = 0.0;
            if (iss >> x >> y >> z) {
                vertices.emplace_back(x, y, z);
            }
        } else if (prefix == "vn") {
            double nx = 0.0, ny = 0.0, nz = 0.0;
            if (iss >> nx >> ny >> nz) {
                Vec3 n = Vec3(nx, ny, nz).normalized();
                if (options.flipWinding) {
                    n = -n;
                }
                normals.push_back(n);
            }
        } else if (prefix == "vt") {
            double u = 0.0, v = 0.0;
            if (iss >> u >> v) {
                uvs.push_back({u, v});
            }
        } else if (prefix == "f") {
            std::vector<ObjFaceVertex> faceVerts;
            std::string tok;
            while (iss >> tok) {
                faceVerts.push_back(parseObjFaceToken(tok));
            }
            if (faceVerts.size() < 3) {
                continue;
            }

            for (std::size_t i = 1; i + 1 < faceVerts.size(); ++i) {
                const ObjFaceVertex& f0 = faceVerts[0];
                const ObjFaceVertex& f1 = options.flipWinding ? faceVerts[i + 1] : faceVerts[i];
                const ObjFaceVertex& f2 = options.flipWinding ? faceVerts[i]     : faceVerts[i + 1];

                const int iv0 = resolveObjIndex(f0.v, vertices.size());
                const int iv1 = resolveObjIndex(f1.v, vertices.size());
                const int iv2 = resolveObjIndex(f2.v, vertices.size());
                if (iv0 < 0 || iv1 < 0 || iv2 < 0) {
                    throw std::runtime_error("ObjLoader::load: indice de vertice invalido no arquivo OBJ");
                }

                Mesh::TriangleIndices tri;
                tri.v0 = static_cast<std::size_t>(iv0);
                tri.v1 = static_cast<std::size_t>(iv1);
                tri.v2 = static_cast<std::size_t>(iv2);

                const int it0 = resolveObjIndex(f0.vt, uvs.size());
                const int it1 = resolveObjIndex(f1.vt, uvs.size());
                const int it2 = resolveObjIndex(f2.vt, uvs.size());
                if (it0 >= 0 && it1 >= 0 && it2 >= 0) {
                    tri.uv0   = static_cast<std::size_t>(it0);
                    tri.uv1   = static_cast<std::size_t>(it1);
                    tri.uv2   = static_cast<std::size_t>(it2);
                    tri.hasUV = true;
                }

                const int in0 = resolveObjIndex(f0.vn, normals.size());
                const int in1 = resolveObjIndex(f1.vn, normals.size());
                const int in2 = resolveObjIndex(f2.vn, normals.size());
                if (in0 >= 0 && in1 >= 0 && in2 >= 0) {
                    tri.n0         = static_cast<std::size_t>(in0);
                    tri.n1         = static_cast<std::size_t>(in1);
                    tri.n2         = static_cast<std::size_t>(in2);
                    tri.hasNormals = true;
                }

                triangles.push_back(tri);
            }
        }
    }

    normalizeVertices(vertices, options.normalizeScale, options.centerOnBase);

    const bool hadNormals = !normals.empty();
    Mesh mesh(id,
              std::move(name),
              std::move(material),
              std::move(vertices),
              std::move(triangles),
              std::move(normals),
              std::move(uvs),
              transform);

    if (!hadNormals && options.smoothNormals) {
        mesh.computeSmoothNormals();
    }

    return mesh;
}

std::shared_ptr<Mesh> ObjLoader::loadShared(uint32_t id,
                                            std::string name,
                                            std::shared_ptr<const Material> material,
                                            const std::string& filePath,
                                            Transform transform,
                                            const ObjLoadOptions& options) {
    return std::make_shared<Mesh>(
        load(id, std::move(name), std::move(material), filePath, transform, options)
    );
}

} // namespace cg
