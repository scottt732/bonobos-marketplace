#include "menu_page.hpp"

namespace {

constexpr uint32_t HINT = 0x8E929E;         // What the view draws less important words in
constexpr uint32_t HINT_ON_GLASS = 0xC4C8D2;        // That is hard to read on glass. The panel's own pages use this.

void brighten(lv_obj_t *obj)
{
    if (lv_obj_check_type(obj, &lv_label_class) &&
            lv_color_eq(lv_obj_get_style_text_color(obj, LV_PART_MAIN), lv_color_hex(HINT))) {
        lv_obj_set_style_text_color(obj, lv_color_hex(HINT_ON_GLASS), 0);
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i) {
        brighten(lv_obj_get_child(obj, static_cast<int32_t>(i)));
    }
}

} // namespace

MenuPage::MenuPage(lv_obj_t *page, xlinx::Pictures pictures, xlinx::Fonts fonts, xlinx::Input input)
{
    lv_obj_t *square = lv_obj_create(page);
    lv_obj_remove_style_all(square);
    lv_obj_set_size(square, SIDE, SIDE);
    lv_obj_align(square, LV_ALIGN_TOP_MID, 0, TOP);
    _view = std::make_unique<xlinx::SceneView>(square, pictures, fonts, input, SIDE);
    lv_obj_set_style_bg_opa(square, LV_OPA_TRANSP, 0);     // The view paints itself black
    brighten(square);
}

void MenuPage::loading(const std::string &label)
{
    xlinx::Scene scene;
    scene.rows.emplace();
    scene.rows->prompt = label;
    scene.rows->loading = true;
    _view->show(scene);
    _has_scene = false;
}

void MenuPage::message(const char *text)
{
    _view->message("", text);
    _has_scene = false;
}

void MenuPage::show(const xlinx::Scene &scene)
{
    _view->show(scene);
    _has_scene = true;
}
