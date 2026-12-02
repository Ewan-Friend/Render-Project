#include "Ident.h"
#include "Globals.h"
#include "RaytraceRenderer.h"

static void resetRaytraceFeatures(RaytraceRenderer &rt) {
    rt.shading = RaytraceRenderer::ShadingMethod::Flat;
    rt.isSoftShadowOn = false;
    rt.isReflectionOn = false;
    rt.isMetalOn = false;
    rt.isGlassOn = false;
    rt.isEnvironmentOn = false;
    rt.isPhotonOn = false;
    rt.isDepthOn = false;
    rt.aperture = 0.0f;
}

void Ident::initialise(Camera &camera, RaytraceRenderer &rt) {
    frame = 0;
    active = true;
    redraw = true;

    loadScene(false);
    currentRenderer = &wireframeRenderer;
    resetRaytraceFeatures(rt);

//    rt.isReflectionOn = true;
//    rt.isMetalOn = true;
//    rt.isGlassOn = true;
//    rt.isPhotonOn = false;
//    rt.isDepthOn = false;
//    rt.aperture = 0.0f;
//    rt.numLights = 36;

    camera.reset();
    while (frame < startFrame) {
        step(camera, rt);
    }
    if (startFrame > 0) {
        int exactStartFrame = startFrame;
        step(camera, rt);
        frame = exactStartFrame;
        active = true;
        redraw = true;
    }
}

constexpr float PI = 3.14159265f;

const int WIRE = 0;
const int RASTER = 90;
const int BALL = 180;
const int FLIP = 310;
const int BACK = 370;
const int LOOK = 430;
const int ZOOM = 460;
const int SWEEP = 520;
const int SHADE = 560;
const int MOVE = 590;
const int DOF = 650;
const int PHOTON = 740;
const int END = 790;
const int METALS = 790;
const int METALS_END = 970;
const int METAL_ORBIT = METALS + 30;
const int METAL_DOLLY_OUT = METALS_END - 30;
const float METAL_ZOOM = 0.68f; 
const int SOFT_LIGHTS = 64;
const int LESS_LIGHTS = 25;
const float metalBaseFocalLength = 2.0f;
const float metalZoomFocalLength = 2.4f;
const float metalDollyFocalLength = 3.4f;

// Scales the camera's distance from its look target
static void dolly(Camera &camera, float ratio) {
    camera.position = camera.lookTarget
        + (camera.position - camera.lookTarget) * ratio;
}

static float ease(float t) {
    return 0.5f * (1.0f - std::cos(PI * t));
}

static float progress(int frame, int start, int len) {
    return float(frame - start) / float(len - 1);
}

void Ident::step(Camera &camera, RaytraceRenderer &rt) {
    if (frame == 0) {
        rt.shading = RaytraceRenderer::ShadingMethod::Phong;
        rt.isEnvironmentOn = true;
    }

    // Wireframe half orbit
    if (frame < RASTER) {
        currentRenderer = &wireframeRenderer;
        camera.isLookingAt = true;
        camera.lookTarget = glm::vec3(0.0f);
        camera.orbitY((2.0f * PI) / 180.0f);
        camera.snapLook();
    }
    // Rasterised half orbit
    else if (frame < BALL) {
        currentRenderer = &modelRenderer;
        camera.orbitY((2.0f * PI) / 180.0f);
        camera.snapLook();
    }
    // Raytraced ball bounce, with a slow orbit
    else if (frame < FLIP) {
        if (frame == BALL) {
            currentRenderer = &raytraceRenderer;
            rt.isReflectionOn = true;
            rt.isMetalOn = true;
            rt.isGlassOn = true;
        }
        animateScene(frame - BALL);
        static float prevBallSway = 0.0f;
        if (frame == BALL) prevBallSway = 0.0f;
        float t = progress(frame, BALL, FLIP - BALL);
        float sway = glm::radians(20.0f) * std::sin(2.0f * PI * t);
        camera.orbitY(sway - prevBallSway);
        camera.snapLook();
        prevBallSway = sway;
    }
    // Rise over to the back side
    else if (frame < BACK) {
        camera.orbitUp(PI / 120.0f);
    }
    // Come back down to the complex model
    else if (frame < LOOK) {
        if (frame == BACK) {
            loadScene(true);
            rt.shading = RaytraceRenderer::ShadingMethod::Phong;
        }
        camera.orbitUp(-PI / 120.0f);
    }
     // Ease look target to the shadow dense area
    else if (frame < ZOOM) {
        static glm::vec3 targetStart;
        const glm::vec3 targetEnd(0.2f, -0.5f, 0.2f);
        if (frame == LOOK) targetStart = camera.lookTarget;
        float t = ease(progress(frame, LOOK, ZOOM - LOOK));
        camera.isLookingAt = true;
        camera.lookTarget = glm::mix(targetStart, targetEnd, t);
        camera.snapLook();
    }
    // Ease zoom in, fixed soft shadow light count
    else if (frame < SWEEP) {
        static glm::vec3 zoomStart;
        static glm::vec3 zoomEnd;
        if (frame == ZOOM) {
            zoomStart = camera.position;
            zoomEnd = glm::mix(zoomStart, camera.lookTarget, 0.6f);
            rt.isSoftShadowOn = true;
            rt.numLights = SOFT_LIGHTS;
        }
        float t = progress(frame, ZOOM, SWEEP - ZOOM);
        camera.position = glm::mix(zoomStart, zoomEnd, ease(t));
        camera.snapLook();
    }
    // Look around the soft shadows
    else if (frame < SHADE) {
        static float prevAngle = 0.0f;
        if (frame == SWEEP) prevAngle = 0.0f;
        float t = progress(frame, SWEEP, SHADE - SWEEP);
        float angle = glm::radians(15.0f) * std::sin(2.0f * PI * t);
        camera.pan(angle - prevAngle);
        prevAngle = angle;
    }
    // Compare shading methods
    else if (frame < MOVE) {
        static glm::vec3 pullbackStartPos;
        static glm::vec3 pullbackEndPos;
        static glm::vec3 pullbackStartTarget;

        const glm::vec3 center(0.0f, 0.0f, 0.0f);
        const glm::vec3 frame0Pos(0.0f, 0.0f, 3.5f);
        const float betweenDefaultAndCenter = 0.4f;
        const int settleFrame = SHADE + 15;

        if (frame == SHADE) {
            pullbackStartPos = camera.position;
            pullbackStartTarget = camera.lookTarget;
            pullbackEndPos = glm::mix(frame0Pos, center, betweenDefaultAndCenter);
            rt.numLights = LESS_LIGHTS;
        }

        if (frame <= settleFrame) {
            float t = ease(progress(frame, SHADE, settleFrame - SHADE + 1));
            camera.isLookingAt = true;
            camera.lookTarget = glm::mix(pullbackStartTarget, center, t);
            camera.position = glm::mix(pullbackStartPos, pullbackEndPos, t);
            camera.snapLook();
        }

        if (frame == settleFrame + 1) rt.shading = RaytraceRenderer::ShadingMethod::Flat;
        if (frame == settleFrame + 6) rt.shading = RaytraceRenderer::ShadingMethod::Gouraud;
        if (frame == settleFrame + 11) rt.shading = RaytraceRenderer::ShadingMethod::Phong;
    }
    // Orbit, double bob and a push in and out (all net zero)
    else if (frame < DOF) {
        static float prevY = 0.0f;
        static float prevUp = 0.0f;
        static float prevDist = 1.0f;
        if (frame == MOVE) {
            prevY = 0.0f;
            prevUp = 0.0f;
            prevDist = 1.0f;
        }
        float t = progress(frame, MOVE, DOF - MOVE);
        float y = glm::radians(20.0f) * std::sin(2.0f * PI * t);
        float up = glm::radians(6.0f) * std::sin(4.0f * PI * t);
        float dist = 1.0f - 0.15f * std::sin(PI * t);
        camera.orbitY(y - prevY);
        camera.orbitUp(up - prevUp);
        dolly(camera, dist / prevDist);
        camera.snapLook();
        prevY = y;
        prevUp = up;
        prevDist = dist;
    }
    // Depth of field: focus pulls far then back, with a dummy zoom
    else if (frame < PHOTON) {
        static float prevY = 0.0f;
        static float prevDist = 1.0f;
        if (frame == DOF) {
            rt.isDepthOn = true;
            rt.aperture = 0.08f;
            prevY = 0.0f;
            prevDist = 1.0f;
            rt.numLights = 1;
        }
        float t = progress(frame, DOF, PHOTON - DOF);
        float focus = 0.5f - 0.5f * std::cos(2.0f * PI * t);
        camera.focalDistance = glm::mix(2.5f, 5.5f, focus);
        float y = glm::radians(8.0f) * std::sin(2.0f * PI * t);
        float dist = 1.0f - 0.2f * std::sin(PI * t);
        camera.orbitY(y - prevY);
        dolly(camera, dist / prevDist);
        camera.snapLook();
        prevY = y;
        prevDist = dist;
    }
    // Photon caustics: off, then on, with a small orbit
    else if (frame < END) {
        static float prevY = 0.0f;
        if (frame == PHOTON) {
            rt.isDepthOn = false;
            rt.aperture = 0.0f;
            camera.focalDistance = 3.5f;
            rt.isPhotonOn = false;
            rt.minBrightnessThreshold = 0;
            rt.lightStrength = 24.0f;
            prevY = 0.0f;
        }
        if (frame == PHOTON + 15) {
            rt.isPhotonOn = true;
            rt.isIndirectOn = true;
            rt.photonsBuilt = false;
        }
        float t = progress(frame, PHOTON, END - PHOTON);
        float y = glm::radians(10.0f) * std::sin(2.0f * PI * t);
        camera.orbitY(y - prevY);
        camera.snapLook();
        prevY = y;
    }
    else if (frame < METALS_END) {
        static glm::vec3 metalOffset;
        static const glm::vec3 tints[3] = {
            glm::vec3(1.0f, 0.72f, 0.24f),   // gold
            glm::vec3(0.55f, 0.58f, 0.62f),  // grey
            glm::vec3(0.75f, 0.05f, 0.05f)   // red
        };
        static const float fuzzes[3] = {0.08f, 0.28f, 0.01f};

        if (frame == METALS) {
            loadMetalBalls();
            camera.isLookingAt = true;
            camera.lookTarget = glm::vec3(0.0f, -0.4f, 0.0f);
            camera.focalDistance = 3.5f;
            metalOffset = camera.position - camera.lookTarget;

            rt.isDepthOn = false;
            rt.aperture = 0.0f;
            rt.isPhotonOn = false;
            rt.isIndirectOn = false;
            rt.isSoftShadowOn = false;
            rt.isReflectionOn = true;
            rt.isMetalOn = true;
            rt.useMetalTint = true;
            rt.shading = RaytraceRenderer::ShadingMethod::Phong;
            rt.minBrightnessThreshold = 0.15;
            rt.lightStrength = 24.0f;
        }

        // Gold, then rough grey, then smooth red (60 frames each)
        int metalIndex = std::min(2, (frame - METALS) / 60);
        rt.metalTint = tints[metalIndex];
        rt.metalFuzz = fuzzes[metalIndex];

        float dist, focal, angle = 0.0f;

        // Zoom in
        if (frame < METAL_ORBIT) {
            float t = ease(progress(frame, METALS, METAL_ORBIT - METALS));
            dist = glm::mix(1.0f, METAL_ZOOM, t);
            focal = glm::mix(metalBaseFocalLength, metalZoomFocalLength, t);
        }
        // Full orbit while zoomed (divides by len, not len - 1,
        // so the dolly-out's first frame isn't a repeat)
        else if (frame < METAL_DOLLY_OUT) {
            float t = float(frame - METAL_ORBIT)
                    / float(METAL_DOLLY_OUT - METAL_ORBIT);
            angle = 2.0f * PI * t;
            dist = METAL_ZOOM;
            focal = metalZoomFocalLength;
        }
        // Dolly-zoom out: cubic eases slowly, then launches sharply.
        // The longer focal length partly offsets the pull-back.
        else {
            float t = progress(frame, METAL_DOLLY_OUT,
                            METALS_END - METAL_DOLLY_OUT);
            float sharp = t * t * t;
            dist = glm::mix(METAL_ZOOM, 1.0f, sharp);
            focal = glm::mix(metalZoomFocalLength,
                            metalDollyFocalLength, sharp);
        }

        camera.position = camera.lookTarget
            + Camera::rotY(angle) * (metalOffset * dist);
        camera.focalLength = focal;
        camera.snapLook();
    }else {
        active = false;
        return;
    }

    frame++;
    redraw = true;
}
