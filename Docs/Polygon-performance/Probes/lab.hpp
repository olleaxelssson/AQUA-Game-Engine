#pragma once
#include <vector>
#include <cstdint>
// Switches of the experiment. All 0: the engine as it is.
struct Lab {
    int cull = 0;      // 1: backfaces of things without holes (clockwise), 2: counterclockwise
    int pos = 0;       // 1: 12-byte stream and no pixel shader in the prepass and shadows
    int ge = 0;        // 1: conservative depth for impostors in the prepass
    int near_ = 0;     // 1: meshes first, near levels first, impostors last
    int sortRoots = 0; // 1: plants from near to far (static camera)
    int farSun = 0;    // 1: cascade 2 only in every second picture. 2: never again
    int hdr = 0;       // 1: RG11B10F
    int flat = 0;      // 1: the color pass has the empty pixel shader
    int nothing = 0;   // bits: 1 color, 2 depth, 4 sun: scissor of one pixel
    int skip = 0;      // bits: 1 no meshes, 2 no impostors (view only)
    int hide = 0;      // 1: plants found hidden by findHidden are left out of the view lists
    int texelBias = 1; // allowed error of shadow casters in texels
    int trim = 0, imp = 0, seq = 0, fast = 0, pre = 0;
    bool find = false; // Finds what is hidden, from the depth below.
    bool grab = false;
    std::vector<float> depth; int w = 0, h = 0; uint16_t back = UINT16_MAX;
    std::vector<uint8_t> hidden; // by Root::index
    size_t tested = 0, gone = 0, inView = 0, goneMeshes = 0, inMeshes = 0;
    double t[8]{};     // ms in parts of gather
    unsigned frame = 0;
};
inline Lab lab;
