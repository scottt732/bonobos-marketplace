#include <cstdio>
#include "convert.hpp"
#include "ui.hpp"

using namespace convert;

namespace {

enum class Page { None, From, To, Ingredient };

constexpr uint32_t COLOR_FROM = 0x3D9BFF, COLOR_TO = 0x2FB98A;
constexpr uint32_t FAST_MS = 70;        // Between steps of the dial

int s_from = CUP, s_to = ML, s_ingredient = 1;
double s_amount = 1;
uint32_t s_turned;
Page s_page;
lv_obj_t *s_screen, *s_root, *s_column;
lv_obj_t *s_from_amount, *s_from_unit, *s_to_amount, *s_to_unit, *s_measure, *s_for;

void refresh()
{
    const double result = convert::convert(s_amount, s_from, s_to, s_ingredient);
    ui::set_text(s_from_amount, format(s_amount, s_from).c_str());
    ui::set_button_text(s_from_unit, unit_text(s_amount, s_from));
    ui::set_text(s_to_amount, format(result, s_to).c_str());
    ui::set_button_text(s_to_unit, unit_text(result, s_to));
    ui::set_text(s_measure, measure(result, s_to).c_str());
    ui::set_hidden(s_for, !needs_ingredient(s_from, s_to));
    ui::set_button_text(s_for, INGREDIENTS[s_ingredient].name);
}

void close_page()
{
    if (s_root) {
        lv_obj_delete_async(s_root);        // It may be what was tapped
    }
    s_root = s_column = nullptr;
    s_page = Page::None;
    refresh();
}

void pick(int index)
{
    if (s_page == Page::Ingredient) {
        s_ingredient = index;
    } else if (s_page == Page::From) {
        // The same quantity in the new unit, unless that makes no sense
        if (possible(s_from, index)) {
            s_amount = convert::convert(s_amount, s_from, index, s_ingredient);
        } else {
            s_amount = UNITS[index].kind == Kind::Temperature ? (index == FAHRENHEIT ? 350 : 180) : 1;
            const int partner[] = {ML, GRAM, index == FAHRENHEIT ? CELSIUS : FAHRENHEIT, CM};
            s_to = index == ML ? CUP : index == GRAM ? OZ : index == CM ? INCH : partner[static_cast<int>(UNITS[index].kind)];
        }
        if (s_to == index) {
            s_to = s_from;
        }
        s_from = index;
    } else {
        if (s_from == index) {
            s_from = s_to;
        }
        s_to = index;
    }
    close_page();
}

void open_page(Page page)
{
    s_page = page;
    s_root = ui::page(s_screen);
    const char *title = page == Page::Ingredient ? "Ingredient" : page == Page::From ? "From" : "To";
    bos_ui_title(s_root, title, [](lv_event_t *) { close_page(); }, nullptr);
    s_column = bos_ui_column(s_root);
    const int count = page == Page::Ingredient ? INGREDIENT_COUNT : UNIT_COUNT;
    for (int i = 0; i < count; i++) {
        if (page == Page::To && !possible(s_from, i)) {
            continue;
        }
        const char *name = page == Page::Ingredient ? INGREDIENTS[i].name : UNITS[i].name;
        ui::set_tag(bos_ui_row(s_column, name, nullptr, [](lv_event_t *e) { pick(static_cast<int>(ui::tag(e))); }, nullptr), i);
    }
}

void swap()
{
    s_amount = convert::convert(s_amount, s_from, s_to, s_ingredient);
    std::swap(s_from, s_to);
    refresh();
}

void start()
{
    auto number = [](const char *name, int otherwise, int count) {
        const int value = bos_get_int(bos_self, name, otherwise);
        return value >= 0 && value < count ? value : otherwise;
    };
    s_from = number("from", CUP, UNIT_COUNT);
    s_to = number("to", ML, UNIT_COUNT);
    s_ingredient = number("ingredient", 1, INGREDIENT_COUNT);
    if (!possible(s_from, s_to)) {
        s_from = CUP, s_to = ML;
    }
    s_amount = bos_get_int(bos_self, "amount", 1000) / 1000.0;
}

void open(lv_obj_t *screen)
{
    s_screen = screen;
    ui::black(screen);
    auto unit = [](int y, uint32_t color, Page page) {
        lv_obj_t *btn = ui::button(s_screen, 150, 46, color, bos_font(24), "", [](lv_event_t *e) {
            open_page(static_cast<Page>(ui::tag(e)));
        }, nullptr);
        ui::set_tag(btn, static_cast<intptr_t>(page));
        lv_obj_align(btn, LV_ALIGN_TOP_MID, 0, y);
        return btn;
    };
    s_from_amount = ui::line(screen, bos_font(44), BOS_COLOR_TEXT, 330, 62);
    s_from_unit = unit(120, COLOR_FROM, Page::From);
    lv_obj_t *swap_button = ui::button(screen, 64, 44, ui::COLOR_CONTROL, bos_font_symbols(24), LV_SYMBOL_LOOP,
                                       [](lv_event_t *) { swap(); }, nullptr);
    lv_obj_align(swap_button, LV_ALIGN_TOP_MID, 0, 182);
    s_to_amount = ui::line(screen, bos_font(44), BOS_COLOR_TEXT, 350, 240);
    s_to_unit = unit(298, COLOR_TO, Page::To);
    s_measure = ui::line(screen, bos_font_text(), BOS_COLOR_HINT, 330, 352);
    s_for = ui::button(screen, 220, 42, ui::COLOR_CONTROL, bos_font_text(), "", [](lv_event_t *) {
        open_page(Page::Ingredient);
    }, nullptr);
    lv_obj_align(s_for, LV_ALIGN_TOP_MID, 0, 388);
    refresh();
}

void close()
{
    s_screen = s_root = s_column = nullptr;
    s_page = Page::None;
    bos_set_int(bos_self, "from", s_from);
    bos_set_int(bos_self, "to", s_to);
    bos_set_int(bos_self, "ingredient", s_ingredient);
    bos_set_int(bos_self, "amount", static_cast<int>(s_amount * 1000 + (s_amount < 0 ? -0.5 : 0.5)));
}

bool back()
{
    if (s_page == Page::None) {
        return false;
    }
    close_page();
    return true;
}

void turn_dial(int steps)
{
    if (s_page != Page::None) {
        bos_ui_scroll(s_column, steps);
        return;
    }
    const bool fast = lv_tick_elaps(s_turned) < FAST_MS || steps > 1 || steps < -1;
    s_turned = lv_tick_get();
    s_amount = turn(s_amount, s_from, steps, fast);
    refresh();
}

} // namespace

extern "C" const bos_app_t bos_app = {
    .start = start, .open = open, .close = close, .pause = nullptr, .resume = nullptr, .back = back,
    .turn = turn_dial, .tick_ms = 1000, .tick = nullptr, .busy = nullptr,
};
