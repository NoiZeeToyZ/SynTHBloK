// ============================================================================
// SynTHBloK GRAIN-FORGE  (shuffle / glitch / robot voice / pulse / warp delay FX chain)
//  IN -> SHUFFLE -> GLITCH -> ROBOT -> PULSE -> WARP DELAY -> OUT, each stage with ON and its own mix.
//  SHUFFLE rearranges the clean beat first, GLITCH breaks it up, ROBOT voices it, PULSE gates and
//  filters it in time, and WARP DELAY echoes it. The delay's feedback can loop back through ROBOT and
//  PULSE (ROUTE), so repeats get "sung" and filtered as they cycle. Clock-locked (120 BPM internal).
// ============================================================================
#include "SynTHBloKGrainForge.hpp"

namespace {

struct SynTHBloKGrainForgeWidget : ModuleWidget {
    SynTHBloKGrainForgeWidget(SynTHBloKGrainForge* module) {
        setModule(module);
        setPanel(APP->window->loadSvg(asset::plugin(pluginInstance, "res/SynTHBloKGrainForge.svg")));
        using namespace rack::componentlibrary;
        const float PW = 203.2f;   // 40 HP
        (void)PW;
        addStdScrews(this);   // polish Nov 29 2026: VCV's screw spots (were 3.5 mm in from each corner)
        addNztFooter(this);
        addLightSwap(this, "res/SynTHBloKGrainForge.svg");   // LIGHT PANEL (Dec 5 2026)
        GFTitle* title = createWidget<GFTitle>(mm2px(Vec(11.5f, 0.f)));   // polish: clear of the top-left screw
        title->box.size = mm2px(Vec(60.f, 7.f));
        addChild(title);

        gfAddPanel(this, module, 0.f, true);
    }
    void appendContextMenu(Menu* menu) override { addLightMenu(menu, module); }   // LIGHT PANEL (Dec 5 2026)
};

} // namespace

Model* modelSynTHBloKGrainForge = createModel<WithLight<SynTHBloKGrainForge>, SynTHBloKGrainForgeWidget>("GrainForge");
