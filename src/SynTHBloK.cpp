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

        addQuadControls(this, module, 0.f);
    }
    void appendContextMenu(Menu* menu) override {
        if (auto* m = dynamic_cast<SynTHBloK*>(module)) addQuadMenu(menu, m);
    }
};

Model* modelSynTHBloK = createModel<SynTHBloK, SynTHBloKWidget>("Quad");
