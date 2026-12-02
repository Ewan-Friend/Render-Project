// ObjParser.cpp
#include "ObjParser.h"
#include "Colour.h"
#include "ModelTriangle.h"
#include "TexturePoint.h"
#include "glm/detail/func_geometric.hpp"
#include "glm/detail/type_vec.hpp"
#include <array>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#include <cstdlib>

/// Takes texture point!
TexturePoint texPoint(const std::vector<glm::vec2> &uvs, const std::string &token) {
    size_t slash = token.find('/');
    if (slash == std::string::npos || token[slash + 1] == '/') return TexturePoint(0, 0);
    glm::vec2 uv = uvs[std::stoi(token.substr(slash + 1)) - 1];
    return TexturePoint(uv.x, 1.0f - uv.y);
}

/// Parse object files into a set of triangles
ModelData parseObj(const std::string &filename, const std::unordered_map<std::string, Material> &pallete){
    std::vector<ModelTriangle> triangles;
    std::vector<glm::vec3> definedNormals;
    std::vector<std::array<glm::vec3, 3>> vertexNormals;
    std::vector<glm::vec2> baryWeightsUV;
    std::vector<std::string> textureTriangles;

    std::string line;
    std::vector<glm::vec3> vertices;
//    Colour colour(80, 80, 169);
    Colour colour(218, 165, 32);
    std::string texture = "";

    std::ifstream ObjFile(filename);

    const float scale_factor = 0.35;
    
    while (std::getline(ObjFile, line)){
        std::istringstream ss(line);
        std::string token;
        ss >> token;

        if (token.empty()) continue;
        if (token == "mtllib") {
            std::string mtlFilename;
            ss >> mtlFilename;
            auto extraMaterials = parseMat(mtlFilename);
        }
        if (token == "usemtl") {
            std::string material;
            ss >> material;
            auto mat = pallete.find(material);
            if (mat != pallete.end()){
                colour = mat->second.colour;
                texture = mat->second.texture;
            }
        }
        if (token == "v") {
            float x, y, z;
            ss >> x >> y >> z;
            vertices.push_back(glm::vec3(x * scale_factor, y * scale_factor, z * scale_factor));
        }
        if (token == "vn") {
            float nx, ny, nz;
            ss >> nx >> ny >> nz;
            definedNormals.push_back(glm::normalize(glm::vec3(nx, ny, nz)));
        }
        if (token == "vt") {
            float u, v;
            ss >> u >> v;
            baryWeightsUV.push_back(glm::vec2(u, v));
        }
        if (token == "f") {
            std::string a, b, c; 
            ss >> a >> b >> c;
            // Takes the indexes as the values before the first slash 
            int ai = std::stoi(a.substr(0, a.find("/"))) - 1;
            int bi = std::stoi(b.substr(0, b.find("/"))) - 1;
            int ci = std::stoi(c.substr(0, c.find("/"))) - 1;

            if (!definedNormals.empty()){
                int nai = std::stoi(a.substr(a.rfind("/") + 1)) - 1;
                int nbi = std::stoi(b.substr(b.rfind("/") + 1)) - 1;
                int nci = std::stoi(c.substr(c.rfind("/") + 1)) - 1;
                vertexNormals.push_back({definedNormals[nai], definedNormals[nbi], definedNormals[nci]});
            }

            glm::vec3 va = vertices[ai];
            glm::vec3 vb = vertices[bi];
            glm::vec3 vc = vertices[ci];

            glm::vec3 normal = glm::normalize(glm::cross((vb - va), (vc - va)));

            ModelTriangle tri(va, vb, vc, colour);
            tri.normal = normal;

            if (!texture.empty() && !baryWeightsUV.empty()) {
                tri.texturePoints[0] = texPoint(baryWeightsUV, a);
                tri.texturePoints[1] = texPoint(baryWeightsUV, b);
                tri.texturePoints[2] = texPoint(baryWeightsUV, c);
            }

            triangles.push_back(tri);
            textureTriangles.push_back(texture);
        }
    }

    if (vertexNormals.empty()) {
        vertexNormals = findVertexNormals(triangles);
    }

    return ModelData{triangles, vertexNormals, textureTriangles};
}

/// Alternate way of defining, dont need to add material file if one doesnt exist
ModelData parseObj(const std::string &filename) {
    return parseObj(filename, {});
}

/// Parse material files into a pallete
std::unordered_map<std::string, Material> parseMat(const std::string &filename){
    std::unordered_map<std::string, Material> pallete;
    std::string line, name;
    std::ifstream ObjFile(filename);

    while (std::getline(ObjFile, line)){
        std::istringstream ss(line);
        std::string token;
        ss >> token;
        if (token.empty()) continue;

        if (token == "newmtl") {
            ss >> name;
        }
        if (token == "Kd") {
            float r, g, b; 
            ss >> r >> g >> b;
            pallete[name].colour = Colour(
                              (int)std::round(r * 255),
                              (int)std::round(g * 255),
                              (int)std::round(b * 255));
        }
        if (token == "map_Kd") {
            std::string texFile;
            ss >> texFile;
            texFile = texFile.substr(texFile.find_last_of("/\\") + 1);
            pallete[name].texture = "textures/" + texFile;
        }
    }

    return pallete;
}

/// Return vertex normals for each triangle
std::vector<std::array<glm::vec3, 3>> findVertexNormals(const std::vector<ModelTriangle> &triangles) {
    std::vector<std::array<glm::vec3, 3>> result(triangles.size());

    for (size_t i = 0; i < triangles.size(); i++){
        for (size_t j = 0; j < 3; j++){
            glm::vec3 sum(0.0f);
            for (size_t i_ = 0; i_ < triangles.size(); i_++){
                for (size_t j_ = 0; j_ < 3; j_++){
                    float errorDistance = glm::distance(triangles[i_].vertices[j_], triangles[i].vertices[j]);
                    if (errorDistance < 0.001f) sum += triangles[i_].normal;
                }
            }
            result[i][j] = glm::normalize(sum);
        }
    }
    return result;
}
