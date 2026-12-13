#include "dm.hpp"

namespace fullbright {

void run() {
    if (memory::isX86())
        return;

    auto lighting = workspace::lighting();
    if (!memory::valid(lighting))
        return;

    auto& saved = api::store();

    saved.setValue("fullbright", lighting, Offsets::Lighting::Ambient, visual::Vec3{1, 1, 1});
    saved.setValue("fullbright", lighting, Offsets::Lighting::OutdoorAmbient, visual::Vec3{1, 1, 1});
    saved.setValue("fullbright", lighting, Offsets::Lighting::Brightness, 2.0f);
    saved.setValue("fullbright", lighting, Offsets::Lighting::ClockTime, 12.0f);
    saved.setValue("fullbright", lighting, Offsets::Lighting::ShadowSoftness, 0.0f);
    saved.setValue("fullbright", lighting, Offsets::Lighting::ExposureCompensation, 0.0f);
    saved.setValue("fullbright", lighting, Offsets::Lighting::GlobalShadows, false);

    auto game = gov::game(memory::base());
    if (workspace::lighting() != lighting)
        return;

    auto render = memory::read<uintptr_t>(game + Offsets::DataModel::ToRenderView1);
    render = memory::read<uintptr_t>(render + Offsets::DataModel::ToRenderView2);
    render = memory::read<uintptr_t>(render + Offsets::DataModel::ToRenderView3);

    if (memory::valid(render))
        saved.setValue("fullbright", render, Offsets::RenderView::LightingValid, false);
}

}
