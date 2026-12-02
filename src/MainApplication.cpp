#include "Globals.h"
#include "Renderer.h"
#include "RasterisedRenderer.h"
#include "SceneBuilder.h"
#include "WireframeRenderer.h"
#include "ModelRenderer.h"
#include "RaytraceRenderer.h"
#include "Camera.h"
#include "SceneTypes.h"
#include "Ident.h"
#include "glm/detail/func_trigonometric.hpp"
#include "glm/detail/type_vec.hpp"
#include <SDL_keycode.h>
#include <string>
#include <vector>

// Define globals for WIDTH and HEIGHT of the window (can be accessed from any renderer)
// Stable: WIDTH = 320, HEIGHT = 240
extern const int WIDTH = 640;
extern const int HEIGHT = 480;

// Define global object and materials files 
extern const std::string COR_OBJECT = "./cornell-box.obj";
extern const std::string COR_MATERIAL = "./cornell-box.mtl";
extern const std::string SPHERE_OBJECT = "./sphere.obj";
extern const std::string BUNNY_OBJECT = "./models/bunny/bunny.obj";
extern const std::string BUNNY_MATERIAL = "./models/bunny/bunny.mtl";
extern const std::string TEX_OBJECT = "./models/t_cornell/textured-cornell-box.obj";
extern const std::string TEX_MATERIAL = "./models/t_cornell/textured-cornell-box.mtl";
extern const std::string HACK_OBJECT = "./models/hackspace/logo.obj";
extern const std::string HACK_MATERIAL = "./models/hackspace/materials.mtl";

extern const std::string COBBLES = "./models/t_cornell/texture.ppm";

DrawingWindow window = DrawingWindow(WIDTH, HEIGHT);
Camera camera;
SceneBuilder sceneBuilder = SceneBuilder();

RasterisedRenderer rasterisedRenderer = RasterisedRenderer();
ModelRenderer modelRenderer = ModelRenderer(camera);
RaytraceRenderer raytraceRenderer = RaytraceRenderer(camera);
WireframeRenderer wireframeRenderer = WireframeRenderer(camera);

Renderer* currentRenderer = &modelRenderer;
bool savingFrames = false;
int frameCounter = 0;
bool redraw = true;
Ident ident = Ident(redraw);
bool autoDemo = true;

// Control variables
float cameraStepSize = 0.25;
float lightStepSize = 0.1;
float theta_step = glm::radians(5.0f);

std::vector<ModelTriangle> SCENE_TRIANGLES;
std::vector<ModelTriangle> SCENE_BASE_TRIANGLES;
std::vector<std::array<glm::vec3, 3>> SCENE_VERTEX_NORMALS;
std::vector<std::string> SCENE_TEXTURE_TRIANGLES;
std::vector<Surface> SCENE_SURFACES;
std::vector<bool> SCENE_SHADINGS;
int ANIM_START;
int ANIM_COUNT;
// PICK SCENE HERE
// TODO: ADD ARGUMENT TO PICK SCENE (MAYBE OVERKILL NO?)
void loadScene(bool complex) {
    const ModelData scene = complex 
        ? sceneBuilder.kitchenSink() 
        : sceneBuilder.animatedSphere();
    SCENE_TRIANGLES = scene.triangles;
    SCENE_BASE_TRIANGLES = scene.triangles;
    SCENE_VERTEX_NORMALS = scene.vertexNormals;
    SCENE_TEXTURE_TRIANGLES = scene.textureTriangles;
    SCENE_SURFACES = scene.surfaces;
    SCENE_SHADINGS = scene.shadings;

    raytraceRenderer.loaded = false;
}

// this is just to load for the ident, i know this is lazy and silly because "oh why couldn't you just add an enum or something to loadScene()"
// to be honest i'm just going to copy and paste the code because this is the last thing im doing...
// fun project though :) DRY FOR THE WIN
void loadMetalBalls() {
    const ModelData scene = sceneBuilder.metalBall();

    SCENE_TRIANGLES = scene.triangles;
    SCENE_BASE_TRIANGLES = scene.triangles;
    SCENE_VERTEX_NORMALS = scene.vertexNormals;
    SCENE_TEXTURE_TRIANGLES = scene.textureTriangles;
    SCENE_SURFACES = scene.surfaces;
    SCENE_SHADINGS = scene.shadings;

    raytraceRenderer.loaded = false;
}

void animateScene(int frame) {
    float gravity = 0.003f;
    float floor_height = 0.0f;
    int squash_length = 6;
    float squash_strength = 0.6;
    static float y = 1.3f, velY = 0.0f, squash = 0.0f;
    if (frame == 0) y = 1.3f, velY = 0.0f, squash = 0.0f;
    static int squashFrames = 0;
    glm::vec3 bottom(FLT_MAX), top(-FLT_MAX);
    for (int i = ANIM_START; i < ANIM_START + ANIM_COUNT; i++) {
        for (int j = 0; j < 3; j++) {
            bottom = glm::min(bottom, SCENE_BASE_TRIANGLES[i].vertices[j]);
            top = glm::max(top, SCENE_BASE_TRIANGLES[i].vertices[j]);
        }
    }
    // Gets middle bottom point to math all over
    glm::vec3 pivot((bottom.x + top.x) * 0.5f, bottom.y, (bottom.z + top.z) * 0.5f);
    float scaleY = 1, scaleXZ = 1;
    if (squashFrames > 0) {
        y = floor_height;
        scaleY = 1.0f - squash * (squashFrames / (float)squash_length);
        scaleXZ = 1.0f / std::sqrt(scaleY);
        squashFrames--;
    } else {
        velY -= gravity; 
        y += velY;
        if (y <= floor_height) {
            y = floor_height;
            if (std::fabs(velY) > 0.005f) {
                squash = std::min(squash_strength, std::fabs(velY) * 3.5f);
                squashFrames = squash_length;
                velY = -velY * 0.79f;
            } else {
                velY = 0.0f;
            }
        }
    }
    glm::vec3 move(frame * 0.002f, y, 0.0f);
    glm::vec3 scale(scaleXZ, scaleY, scaleXZ);
    for (int i = ANIM_START; i < ANIM_START + ANIM_COUNT; i++) {
        for (int j = 0; j < 3; j++) {
            glm::vec3 local = SCENE_BASE_TRIANGLES[i].vertices[j] - pivot;
            SCENE_TRIANGLES[i].vertices[j] = pivot + local * scale + move;
        }
        SCENE_TRIANGLES[i].normal = glm::normalize(glm::cross(
            SCENE_TRIANGLES[i].vertices[1] - SCENE_TRIANGLES[i].vertices[0],
            SCENE_TRIANGLES[i].vertices[2] - SCENE_TRIANGLES[i].vertices[0]
        ));
    }
}


void handleEvent(SDL_Event event, DrawingWindow &window) {
	if (event.type == SDL_KEYDOWN) {
        redraw = true;
        if (event.key.keysym.sym == SDLK_l) camera.toggleLookAt();
        else if (event.key.keysym.sym == SDLK_LEFT) camera.translate(glm::vec3(-cameraStepSize, 0, 0));
        else if (event.key.keysym.sym == SDLK_RIGHT) camera.translate(glm::vec3(cameraStepSize, 0, 0));
        else if (event.key.keysym.sym == SDLK_UP) camera.translate(glm::vec3(0, cameraStepSize, 0));
        else if (event.key.keysym.sym == SDLK_DOWN) camera.translate(glm::vec3(0, -cameraStepSize, 0));
        else if (event.key.keysym.sym == SDLK_MINUS) camera.translate(glm::vec3(0, 0, cameraStepSize));
        else if (event.key.keysym.sym == SDLK_EQUALS) camera.translate(glm::vec3(0, 0, -cameraStepSize));
        // Pan
        else if (event.key.keysym.sym == SDLK_d) camera.pan(theta_step);
        else if (event.key.keysym.sym == SDLK_a) camera.pan(-theta_step);
        // Tilt
        else if (event.key.keysym.sym == SDLK_w) camera.tilt(-theta_step);
        else if (event.key.keysym.sym == SDLK_s) camera.tilt(theta_step);
        // Orbit
        else if (event.key.keysym.sym == SDLK_PERIOD) camera.orbitY(-theta_step);
        else if (event.key.keysym.sym == SDLK_COMMA) camera.orbitY(theta_step);
        else if (event.key.keysym.sym == SDLK_SLASH) camera.orbitUp(theta_step);
        else if (event.key.keysym.sym == SDLK_QUOTE) camera.orbitUp(-theta_step);
        else if (event.key.keysym.sym == SDLK_q) camera.reset();
        // Light Positioning
        else if (event.key.keysym.sym == SDLK_z) raytraceRenderer.lightPos.x -= lightStepSize;
        else if (event.key.keysym.sym == SDLK_x) raytraceRenderer.lightPos.x += lightStepSize;
        else if (event.key.keysym.sym == SDLK_c) raytraceRenderer.lightPos.y -= lightStepSize;
        else if (event.key.keysym.sym == SDLK_v) raytraceRenderer.lightPos.y += lightStepSize;
        else if (event.key.keysym.sym == SDLK_b) raytraceRenderer.lightPos.z -= lightStepSize;
        else if (event.key.keysym.sym == SDLK_n) raytraceRenderer.lightPos.z += lightStepSize;
        else if (event.key.keysym.sym == SDLK_TAB) savingFrames = !savingFrames;
        else if (event.key.keysym.sym == SDLK_RETURN) window.toggleFullscreen();
        // Change renderers
        else if (event.key.keysym.sym == SDLK_1) currentRenderer = &raytraceRenderer;
        else if (event.key.keysym.sym == SDLK_2) currentRenderer = &modelRenderer;
        else if (event.key.keysym.sym == SDLK_3) currentRenderer = &wireframeRenderer;
        // Change shaders
        else if (event.key.keysym.sym == SDLK_4) raytraceRenderer.shading = 
            (raytraceRenderer.shading != RaytraceRenderer::ShadingMethod::Gouraud) ? 
                raytraceRenderer.shading = RaytraceRenderer::ShadingMethod::Gouraud : 
                raytraceRenderer.shading = RaytraceRenderer::ShadingMethod::Flat; 
        else if (event.key.keysym.sym == SDLK_5) raytraceRenderer.shading = 
            (raytraceRenderer.shading != RaytraceRenderer::ShadingMethod::Phong) ? 
                raytraceRenderer.shading = RaytraceRenderer::ShadingMethod::Phong : 
                raytraceRenderer.shading = RaytraceRenderer::ShadingMethod::Flat; 
        // toggle soft shadows 
        else if (event.key.keysym.sym == SDLK_h) raytraceRenderer.isSoftShadowOn = !raytraceRenderer.isSoftShadowOn; 
        // toggle reflections (mirrors) 
        else if (event.key.keysym.sym == SDLK_r) raytraceRenderer.isReflectionOn = !raytraceRenderer.isReflectionOn; 
        // toggle glass materials
        else if (event.key.keysym.sym == SDLK_g) raytraceRenderer.isGlassOn = !raytraceRenderer.isGlassOn; 
        // toggle metal surfaces
        else if (event.key.keysym.sym == SDLK_m) raytraceRenderer.isMetalOn = !raytraceRenderer.isMetalOn;
        // toggle environment maps 
        else if (event.key.keysym.sym == SDLK_e) raytraceRenderer.isEnvironmentOn = !raytraceRenderer.isEnvironmentOn;
        // ADDITIONAL
        // toggle depth of field
        else if (event.key.keysym.sym == SDLK_f) raytraceRenderer.isDepthOn = !raytraceRenderer.isDepthOn;
        else if (event.key.keysym.sym == SDLK_SPACE && event.key.repeat == 0){ 
            autoDemo = false;
            ident.initialise(camera, raytraceRenderer);
            savingFrames = true;
            frameCounter = 0;
        }
	}
}

// Automatic animation on load (animationg data)
int demoFrame = 0;
const int demoCycleLen = 900;
float prevY = 0.0f;
float prevUp = 0.0f;
float prevDist = 1.0f;
int main(int argc, char *argv[]) {
	SDL_Event event;
    loadScene(true);
	while (true) {

		// We MUST poll for events - otherwise the window will freeze !
		if (window.pollForInputEvents(event)) handleEvent(event, window);
		// In C++ we can't use "." notation for dynamic dispatch, so we have to use -> instead :o(
//      currentRenderer->draw(window);

        if (autoDemo) {
            constexpr float PI = 3.14159265f;
            int f = demoFrame % demoCycleLen;
            if (f == 0) {
                prevY = 0.0f;
                prevUp = 0.0f;
                prevDist = 1.0f;
            }
            float t = float(f) / float(demoCycleLen - 1);

            float y    = 2.0f * PI * t;
            float up   = glm::radians(10.0f) * std::sin(4.0f * PI * t);
            float dist = 1.0f - 0.25f * std::sin(2.0f * PI * t);

            camera.orbitY(y - prevY);
            camera.orbitUp(up - prevUp);
            camera.position = camera.lookTarget
                + (camera.position - camera.lookTarget) * (dist / prevDist);
            camera.snapLook();

            prevY = y;
            prevUp = up;
            prevDist = dist;

            demoFrame++;
            redraw = true;
        }
        else if (ident.active) {
            ident.step(camera, raytraceRenderer);
            if (!ident.active) savingFrames = false;
        }

        if (redraw){
            std::cout << "drawing frame " << ident.frame << std::endl;
            currentRenderer->draw(window);
            std::cout << "done" << std::endl;

            if(savingFrames) {
                std::string paddedCounter = std::to_string(ident.frame);
                while(paddedCounter.length() < 6) paddedCounter = "0" + paddedCounter;
                // Use whichever image file format works best on your platform (comment out the one you don't need)
                window.savePPM("saved-frames", paddedCounter + ".ppm");
                window.saveBMP("saved-frames", paddedCounter + ".bmp");
            }
            redraw = false;
        }

		// Need to ask the SDL window to render the frame, otherwise nothing actually gets shown on the screen !
		window.renderFrame();


	}
}
