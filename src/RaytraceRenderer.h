#pragma once

#include <array>
#include <cfloat>
#include <sys/types.h>
#include <vector>
#include <glm/glm.hpp>
#include "Camera.h"
#include "DrawingWindow.h"
#include "Renderer.h"
#include "ModelTriangle.h"
#include "TextureMap.h"
#include "SceneTypes.h"
#include <unordered_map>
#include <RayTriangleIntersection.h>
#include "glm/detail/type_vec.hpp"

class RaytraceRenderer: public Renderer {
    public:
        RaytraceRenderer(Camera &c) : camera(c) {}
        void draw(DrawingWindow &window) override;

        // Data
        std::vector<ModelTriangle> triangles;
        std::vector<std::array<glm::vec3, 3>> vertexNormals;
        std::vector<std::string> textureTriangles;
        std::unordered_map<std::string, TextureMap> textures;
        std::vector<Surface> surfaces;
        std::vector<TextureMap> cubemapFaces;
        std::vector<bool> shadings;
        std::vector<Photon> photons;

        /// Base position of the light
        glm::vec3 lightPos = glm::vec3(0, 0.8, 0);
        /// Types of shading that the renderer can take
        enum class ShadingMethod { Flat = 0, Gouraud = 1, Phong = 2 };
        /// What the current shading method is
        ShadingMethod shading = ShadingMethod::Phong;
        /// Toggles
        bool isSoftShadowOn = false;
        bool isReflectionOn = true;
        bool isMetalOn = true;
        bool isEnvironmentOn = true;
        bool isGlassOn = true;
        bool isDepthOn = false;
        bool isPhotonOn = true;
        bool isIndirectOn = true;
        bool photonsBuilt = false;
        bool useMetalTint = false;

        /// The maximum distance the camera will render
        float renderDistance = FLT_MAX;
        /// How bright the light is
        float lightStrength = 24.0f;
        /// "Strength" of the specular lighting (shininess)
        int specularExponent = 128;
        /// How dark a pixel can be
        float minBrightnessThreshold = 0.1;
        /// How many light points there are in the source (for soft shadows)
        float numLights = 32;
        /// How spread out the light source is (for soft shadows)
        float lightSpread = 0.25;
        /// How much light a mirror reflects
        float reflectiveness = 0.75;
        /// How many times multiple mirrors can reflect light
        int maxBounces = 3;
        /// "Fuzziness" of metal
        float metalFuzz = 0.125;
        /// How many metal fuzz samples are taken to average over
        int fuzzSamples = 32;
        /// Tint of the metal 
        glm::vec3 metalTint = glm::vec3(1.0f);
        /// "Size" of the lens opening
        float aperture = 0.05;
        /// How many samples are taken for depth of field
        int depthSamples = 25;
        /// Number of points in the star bokeh
        const int starPoints = 5;
        /// How far in star notches go
        const float innerRatio = 0.4f;
        /// The "shift" of a ray through glass material
        float indexOfRefraction = 1.5;
        /// How many bounces a photon can go through at the maximum
        int photonBounces = 7;
        /// How many phtons are cast
        int numPhotons = 100000;
        /// How far a photon has to be to be considered by a point
        float photonRadius = 0.1;
        /// Radius for an "indirect" photon 
        float indirectRadius = 0.4;
        /// Multiply brightness of indirect part
        float indirect = 0.6;
        /// Multiply brightness of the caustic part
        float caustic = 0.6;

        bool loaded = false;
    private:
        Camera &camera;

        float lightLevel(const glm::vec3 &point);
        bool inShadow(const glm::vec3 &point, const glm::vec3 &normal, int triIndex, const glm::vec3 &light);
        float ShadowStrength(const glm::vec3 point, const glm::vec3 &normal, int triIndex);
        float angleOfIncidence(const glm::vec3 &point, glm::vec3 normal);
        float specularLight(const glm::vec3 &point, glm::vec3 normal, int N, glm::vec3 view);
        glm::vec3 getCubemapColour(glm::vec3 dir);
        Colour getTextureColour(
            const ModelTriangle &tri,
            const glm::vec3 &point,
            int triIndex
        );
        glm::vec3 getReflectColour(
            const glm::vec3 &point, 
            glm::vec3 normal, 
            int index, 
            glm::vec3 view,
            int bouncesLeft,
            float fuzz = 0,
            glm::vec3 albedo = glm::vec3(1.0f),
            uint32_t seed = 0
        );
        glm::vec3 refract(
                glm::vec3 view,
                glm::vec3 normal,
                bool &didrefract
        );
        glm::vec3 getGlassColour(
            const glm::vec3 &point, 
            glm::vec3 normal, 
            int index, 
            glm::vec3 view, 
            int bouncesLeft,
            uint32_t seed
        );
        void tracePhoton(
            glm::vec3 origin, 
            glm::vec3 dir, 
            glm::vec3 power, 
            uint32_t &seed
        );
        void buildPhotonMap();
        void buildKdTree(
            int lowest, 
            int highest, 
            int depth
        );
        glm::vec3 sumPhotons(
            int lowest,
            int highest,
            int depth,
            const glm::vec3 &point,
            const glm::vec3 &normal,
            float radius,
            bool wantCaustic
        );
        glm::vec3 getPhotonLight(
            const glm::vec3 &point,
            const glm::vec3 &normal,
            float radius,
            bool wantCaustic,
            float scale
        );
        glm::vec3 calculatePointColour(
            const glm::vec3 &point, 
            const glm::vec3 &normal, 
            const ModelTriangle &tri, 
            int triIndex
        ); 
        glm::vec3 gouraudShading(
            RayTriangleIntersection intersection, 
            glm::vec3 hitPoint,
            std::array<glm::vec3, 3> vNormals
        );
        glm::vec3 phongShading(
            RayTriangleIntersection intersection, 
            glm::vec3 hitPoint,
            std::array<glm::vec3, 3> vNormals
        );
        glm::vec3 rayTrace(glm::vec3 origin, glm::vec3 direction, uint32_t seed, int bouncesLeft, int ignoreIndex = -1);
        void animateBounce(int frame);
};
