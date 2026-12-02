#include "ModelRenderer.h"
#include "DrawingWindow.h"
#include "RasterisedRenderer.h"
#include "Globals.h"
#include <CanvasPoint.h>
#include <Colour.h>

// RASTERISED RENDERER FOR 3D MODELS(dont trust the names)
void ModelRenderer::draw(DrawingWindow &window) {
    window.clearPixels();
    RasterisedRenderer::clearDepth();
    camera.update();

    //if (!loaded){
        //auto pallete = parseMat(COR_MATERIAL);
        //triangles = parseObj(COR_OBJECT, pallete);
        //loaded = true;
    //}

    for (ModelTriangle &tri : SCENE_TRIANGLES){
        if (!camera.inFront(tri.vertices[0]) || !camera.inFront(tri.vertices[1]) || !camera.inFront(tri.vertices[2])) continue;
        CanvasPoint v0, v1, v2;
        v0 = camera.projectVertexOntoCanvasPoint(tri.vertices[0]);
        v1 = camera.projectVertexOntoCanvasPoint(tri.vertices[1]);
        v2 = camera.projectVertexOntoCanvasPoint(tri.vertices[2]);
        RasterisedRenderer::createFilled(CanvasTriangle(v0, v1, v2), tri.colour, window);
    }
}
