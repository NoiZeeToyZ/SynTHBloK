#include "plugin.hpp"
#include "SynTHBloK.hpp"
#include "SynTHBloKPoly.hpp"
#include "SynTHBloKStereo.hpp"
#include "SynTHBloKFXModule.hpp"
#include "SynTHBloKMix24.hpp"
#include "QuadCore.hpp"


struct SynTHBloKWidget : ModuleWidget {
    SynTHBloKWidget(SynTHBloK* module) {
        setModule(module);
        setPanel(createPanel(asset::plugin(pluginInstance, "res/SynTHBloK.svg")));

        using namespace rack::componentlibrary;

        // Panel polish (Nov 29 2026): VCV screw spots + NoiZee ToYz lettering on the bottom rail
        addStdScrews(this);
        addNztFooter(this);
        addLightSwap(this, "res/SynTHBloK.svg");   // LIGHT PANEL (Dec 5 2026): the menu's light face

        addQuadControls(this, module, 0.f);
    }
    void appendContextMenu(Menu* menu) override {
        addLightMenu(menu, module);   // LIGHT PANEL (Dec 5 2026)
        if (auto* m = dynamic_cast<SynTHBloK*>(module)) addQuadMenu(menu, m);
    }
};

Model* modelSynTHBloK = createModel<WithLight<SynTHBloK>, SynTHBloKWidget>("Quad");
