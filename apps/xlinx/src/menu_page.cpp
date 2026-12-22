#include "menu_page.hpp"

MenuPage::MenuPage(lv_obj_t *page, xlinx::Pictures pictures, xlinx::Fonts fonts, xlinx::Input input)
{
    lv_obj_t *square = lv_obj_create(page);
    lv_obj_remove_style_all(square);
    lv_obj_set_size(square, SIDE, SIDE);
    lv_obj_align(square, LV_ALIGN_TOP_MID, 0, TOP);
    _view = std::make_unique<xlinx::SceneView>(square, pictures, fonts, input, SIDE);
    lv_obj_set_style_bg_opa(square, LV_OPA_TRANSP, 0);     // The view paints itself black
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
