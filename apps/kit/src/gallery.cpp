#include "gallery.hpp"

#include <cmath>
#include "words.hpp"

using namespace kit;

namespace {

// Runs until the object is gone
void every(lv_obj_t *obj, uint32_t ms, std::function<void()> what)
{
    struct Job {
        std::function<void()> what;
        lv_timer_t *timer;
    };
    auto *job = new Job{std::move(what), nullptr};
    job->timer = lv_timer_create([](lv_timer_t *timer) { static_cast<Job *>(lv_timer_get_user_data(timer))->what(); }, ms, job);
    lv_obj_add_event_cb(obj, [](lv_event_t *e) {
        auto *done = static_cast<Job *>(lv_event_get_user_data(e));
        lv_timer_delete(done->timer);
        delete done;
    }, LV_EVENT_DELETE, job);
}

// The title has some 210 pixels beside the button that goes back
lv_obj_t *column(Stage &stage, const char *title)
{
    return page(stage.root(), {.title = title})->content();
}

void buttons(Stage &stage)
{
    lv_obj_t *in = column(stage, "Buttons");
    const Ref<Button> count = button(in, {.label = "Press me", .id = "count", .primary = true});
    count->on_press([count, presses = 0]() mutable {
        presses++;
        count->set_label("Pressed " + std::to_string(presses) + (presses == 1 ? " time" : " times"));
    });
    lv_obj_t *row = in_a_row(in);
    button(row, {.label = "Soft", .variant = Variant::Soft});
    button(row, {.label = "Outline", .variant = Variant::Outline});
    row = in_a_row(in);
    button(row, {.label = "Ghost", .variant = Variant::Ghost});
    button(row, {.label = "Danger", .icon = &icons::trash, .tone = Tone::Danger});
    section(in, "Sizes");
    row = in_a_row(in);
    button(row, {.label = "S", .id = "small", .size = Size::Small});
    button(row, {.label = "M", .id = "medium"});
    button(row, {.label = "L", .id = "large", .size = Size::Large});
    section(in, "With an icon");
    row = in_a_row(in);
    icon_button(row, icons::heart, "Like", {}, Variant::Solid);
    icon_button(row, icons::bell, "Alerts", {});
    icon_button(row, icons::settings, "Settings", {}, Variant::Outline);
    icon_button(row, icons::more, "More", {}, Variant::Ghost);
    section(in, "Busy, and off");
    const Ref<Button> load = button(in, {.label = "Load", .icon = &icons::refresh, .variant = Variant::Soft, .width = FILL});
    load->on_press([load] { load->set_loading(true); });
    every(load->obj(), 500, [load, ticks = 0]() mutable {
        ticks = load->loading() ? ticks + 1 : 0;
        if (ticks == 4) {
            load->set_loading(false);
        }
    });
    button(in, {.label = "Not now", .width = FILL})->set_enabled(false);
}

void switches(Stage &stage)
{
    lv_obj_t *in = column(stage, "Switches");
    toggle(in, {.label = "Wi-Fi", .on = true, .width = FILL});
    toggle(in, {.label = "Night light", .width = FILL});
    section(in, "Checkboxes");
    checkbox(in, {.label = "Remember me", .on = true, .width = FILL});
    checkbox(in, {.label = "Send reports", .width = FILL});
    section(in, "Radio group");
    radio(in, {.label = "Units", .choices = {{"", "Metric"}, {"", "Imperial"}, {"", "Whatever fits"}}});
    section(in, "Chips");
    lv_obj_t *row = in_a_row(in);
    chip(row, {.label = "Vegan", .on = true});
    chip(row, {.label = "Quick"});
    chip(row, {.label = "Spicy", .icon = &icons::flame});
    chip(row, {.label = "Cold", .icon = &icons::snow});
}

void choices(Stage &stage)
{
    lv_obj_t *in = column(stage, "Choices");
    segmented(in, {.label = "Period", .choices = {{"", "Day"}, {"", "Week"}, {"", "Month"}}, .chosen = 1, .width = FILL});
    select(in, {.label = "Fruit", .choices = {{"", "Apple"}, {"", "Banana"}, {"", "Cherry"}, {"", "Damson"}, {"", "Elderberry"}, {"", "Fig"}}});
    const Ref<Stage> here(&stage);
    const auto say = [here](const char *what) {
        return [here, what] {
            if (here) {
                toast(*here, {.text = what, .icon = &icons::check, .tone = Tone::Success});
            }
        };
    };
    lv_obj_t *row = in_a_row(in);
    menu(row, {.label = "Menu", .items = {{.label = "Share", .icon = &icons::share, .on_press = say("Shared")},
                                         {.label = "Edit", .icon = &icons::edit, .on_press = say("Edited")},
                                         {.label = "Delete", .icon = &icons::trash, .tone = Tone::Danger, .on_press = say("Deleted")}}});
    menu(row, {.label = "Around", .icon = &icons::grid, .items = {{.label = "Heat", .icon = &icons::flame, .on_press = say("Heating")},
                                                                 {.label = "Cool", .icon = &icons::snow, .on_press = say("Cooling")},
                                                                 {.label = "Dry", .icon = &icons::drop, .on_press = say("Drying")},
                                                                 {.label = "Night", .icon = &icons::moon, .on_press = say("Night mode")},
                                                                 {.label = "Off", .icon = &icons::power, .on_press = say("Off")}},
               .radial = true});
    section(in, "Tabs");
    static const char *const about[] = {"Three lamps are on.", "It is 21 degrees.", "Nothing is playing.", "All doors are shut.", "Nobody is there."};
    const Ref<Tabs> room = tabs(in, {.label = "Room", .choices = {{"", "Lights"}, {"", "Heat"}, {"", "Music"}, {"", "Doors"}, {"", "Camera"}}});
    const Ref<Text> words = text(in, {.text = about[0], .muted = true});
    room->on_change([words](int i) {
        if (words) {
            words->set_text(about[i]);
        }
    });
    section(in, "Wheel");
    wheel(in, {.label = "Size", .items = {"Tiny", "Small", "Medium", "Large", "Huge"}, .chosen = 2});
    breadcrumb(in, "Path", {{"", "Home"}, {"", "Music"}, {"", "Jazz"}});
}

void sliders(Stage &stage)
{
    lv_obj_t *in = column(stage, "Values");
    slider(in, {.label = "Volume", .value = 40, .unit = "%"});
    slider(in, {.label = "Lamp", .value = 70, .step = 5, .icon = &icons::sun});
    range_slider(in, {.label = "Comfort", .low = 19, .high = 23, .min = 10, .max = 30, .unit = "\xC2\xB0"});
    number(in, {.label = "Servings", .value = 4, .min = 1, .max = 12, .width = FILL});
    rating(in, {.label = "Stars", .value = 3});
}

void thermostat(Stage &stage)
{
    const Ref<Dial> heat = dial(stage.root(), {.label = "Living room", .value = 21, .min = 5, .max = 30, .step = 0.5f, .unit = "\xC2\xB0", .icon = &icons::flame, .size = 360});
    lv_obj_align(heat->obj(), LV_ALIGN_CENTER, 0, 24);
}

void figures(Stage &stage)
{
    lv_obj_t *in = column(stage, "Figures");
    stat(in, {.label = "Steps today", .value = "8,412", .change = "+4%"});
    const Ref<Sparkline> line = sparkline(in, {.values = {3, 5, 4, 8, 6, 9, 7, 11, 9, 12}, .height = 70});
    every(line->obj(), 900, [line, at = 0]() mutable { line->push(8 + 4 * sinf(static_cast<float>(++at) * 0.7f)); });
    gauge(in, {.label = "Humidity", .value = 48, .unit = "%", .bands = {{30, Tone::Warning}, {60, Tone::Success}, {100, Tone::Danger}}, .size = 230});
    section(in, "On the way");
    const Ref<Progress> bar = progress(in, {.label = "Copying"});
    lv_obj_t *row = in_a_row(in, 28);
    const Ref<ProgressRing> ring = progress_ring(row, {.size = 110});
    spinner(row, Size::Large);
    every(bar->obj(), 700, [bar, ring, at = 0]() mutable {
        at = (at + 1) % 16;
        const float now = LV_MIN(1.0f, static_cast<float>(at) / 14);
        bar->set(now);
        if (ring) {
            ring->set(now);
        }
    });
    section(in, "Still loading");
    skeleton(in, SkeletonShape::Line);
    skeleton(in, SkeletonShape::Line, 220);
    skeleton(in, SkeletonShape::Box, FILL, 90);
}

void rows(Stage &stage)
{
    lv_obj_t *in = column(stage, "Cards");
    section(in, "Home", "4 devices");
    lv_obj_t *box = card(in, {.flush = true})->content();
    row(box, {.label = "Wi-Fi", .value = "Attic", .icon = &icons::wifi, .trailing = Trailing::Chevron, .on_press = [] {}});
    row(box, {.label = "Porch", .detail = "On until sunrise", .icon = &icons::bulb, .tone = Tone::Primary, .trailing = Trailing::Switch, .on = true});
    row(box, {.label = "Ada Byron", .avatar = "Ada Byron", .trailing = Trailing::Check, .on = true});
    row(box, {.label = "Forget", .icon = &icons::trash, .tone = Tone::Danger, .on_press = [] {}});
    lv_obj_t *people = in_a_row(card(in, {.title = "Who is home", .text = "Two of three"})->content());
    avatar(people, {.name = "Ada Byron", .dot = true});
    avatar(people, {.name = "Max Planck", .tone = Tone::Success, .dot = true});
    avatar(people, {.icon = &icons::person, .tone = Tone::Neutral});
    lv_obj_t *badges = in_a_row(in);
    badge(badges, {.text = "New"});
    badge(badges, {.text = "Paid", .tone = Tone::Success, .variant = Variant::Soft});
    badge(badges, {.text = "3", .tone = Tone::Danger});
    divider(in, "Questions");
    accordion(in, {.label = "How long does it last?", .text = "About two days, or a week if nobody turns it."});
    accordion(in, {.label = "Can it get wet?", .text = "Rather not."});
}

void stories(Stage &stage)
{
    lv_obj_t *in = column(stage, "Steps");
    const Ref<Steps> way = steps(in, {"Account", "Address", "Pay"}, 1);
    lv_obj_t *row = in_a_row(in);
    button(row, {.label = "Back", .id = "step-back", .variant = Variant::Soft, .size = Size::Small, .on_press = [way] { way->set(LV_MAX(0, way->now() - 1)); }});
    button(row, {.label = "Next", .id = "step-next", .size = Size::Small, .on_press = [way] { way->set(LV_MIN(3, way->now() + 1)); }});
    section(in, "Timeline");
    timeline(in, {{.title = "Ordered", .detail = "Two parcels", .time = "9:12"}, {.title = "Packed", .time = "11:40"}, {.title = "On its way", .done = false}});
    section(in, "Table");
    table(in, {.head = {"Day", "High", "Low"}, .rows = {{"Monday", "21", "12"}, {"Tuesday", "19", "11"}, {"Wednesday", "23", "14"}}, .align = {Align::Left, Align::Right, Align::Right}});
}

void messages(Stage &stage)
{
    lv_obj_t *in = column(stage, "Messages");
    const Ref<Stage> here(&stage);
    lv_obj_t *row = in_a_row(in);
    button(row, {.label = "Dialog", .on_press = [here] {
        dialog(*here, {.title = "Delete this recipe?", .text = "It is gone from all your devices.", .icon = &icons::trash, .tone = Tone::Danger,
                       .buttons = {{.label = "Keep"}, {.label = "Delete", .tone = Tone::Danger, .on_press = [here] {
                           if (here) {
                               toast(*here, {.text = "Deleted", .icon = &icons::trash, .action = "Undo"});
                           }
                       }}}});
    }});
    button(row, {.label = "Sheet", .variant = Variant::Soft, .on_press = [here] {
        lv_obj_t *on = sheet(*here, {.title = "Lamp"})->content();
        slider(on, {.label = "Brightness", .value = 60, .unit = "%"});
        toggle(on, {.label = "Follow the sun", .on = true, .width = FILL});
        segmented(on, {.label = "Colour", .choices = {{"", "Warm"}, {"", "Cool"}}, .width = FILL});
    }});
    row = in_a_row(in);
    button(row, {.label = "Toast", .variant = Variant::Soft, .on_press = [here] { toast(*here, {.text = "Moved to the archive", .icon = &icons::check, .tone = Tone::Success, .action = "Undo"}); }});
    const Ref<Button> tip = button(row, {.label = "Hint", .variant = Variant::Soft});
    tip->on_press([tip] { hint(*tip, "Says a few words"); });
    const Ref<Button> speaker = button(in, {.label = "Popover", .icon = &icons::speaker, .variant = Variant::Outline});
    speaker->on_press([speaker] {
        lv_obj_t *on = popover(*speaker)->content();
        slider(on, {.label = "Kitchen", .value = 30});
        toggle(on, {.label = "Mute", .width = FILL});
    });
    alert(in, {.title = "Update ready", .text = "It takes about a minute.", .can_close = true});
    alert(in, {.title = "Battery low", .text = "10% left.", .tone = Tone::Warning});
    alert(in, {.title = "Saved", .tone = Tone::Success});
    empty(in, {.icon = &icons::music, .title = "Nothing here yet", .text = "Songs you like show up here."});
}

void code(Stage &stage)
{
    const Ref<Stage> here(&stage);
    const Ref<Keypad> keys = keypad(stage.root(), {.label = "Try 1 2 3 4"});
    lv_obj_align(keys->obj(), LV_ALIGN_CENTER, 0, 24);
    keys->on_done([here, keys](const std::string &all) {
        if (all == "1234") {
            toast(*here, {.text = "Open", .icon = &icons::lock, .tone = Tone::Success});
        } else {
            keys->wrong();
        }
    });
}

void time_and_day(Stage &stage)
{
    lv_obj_t *in = column(stage, "Time");
    time_picker(in, {.label = "Wake up", .hour = 6, .minute = 45, .step = 5});
    time_picker(in, {.label = "Tea", .hour = 16, .minute = 0, .step = 15, .twelve = true});
    calendar(in, {.date = {2026, 12, 22}, .marked = [](const Date &day) { return day.day % 9 == 4; }});
}

void color(Stage &stage)
{
    const Ref<ColorPicker> lamp = color_picker(stage.root(), {.label = "Lamp", .hue = 200, .light = 55, .size = 360});
    lv_obj_align(lamp->obj(), LV_ALIGN_CENTER, 0, 24);
}

void pages(Stage &stage)
{
    const Ref<Carousel> all = carousel(stage.root(), {.label = "Rooms", .width = 330, .height = 270});
    lv_obj_center(all->obj());
    lv_obj_t *in = all->add_page("Kitchen");
    stat(in, {.label = "Kitchen", .value = "21.5\xC2\xB0", .change = "+0.5", .icon = &icons::flame});
    in = all->add_page("Garden");
    sparkline(in, {.values = {4, 6, 9, 12, 14, 13, 10, 7}, .bars = true, .height = 90});
    text(in, {.text = "Rain until seven", .muted = true});
    in = all->add_page("Battery");
    progress_ring(in, {.value = 0.72f, .size = 170});
}

void music(Stage &stage)
{
    struct Track {
        const char *title, *artist;
        float seconds;
    };
    static const Track tracks[] = {{"Night Drive", "The Lanterns", 230}, {"Paper Boats", "Mira Holt", 184}, {"A Longer Name Than Most Songs Have", "Quartet of Five", 312}};
    struct Player {
        int track = 0;
        float at = 84;
        bool playing = true;
        Ref<NowPlaying> screen;
        void go(int by)
        {
            track = around(track + by, 3);
            at = 0;
            screen->set_track(tracks[track].title, tracks[track].artist, tracks[track].seconds);
        }
    };
    auto *player = new Player;          // As long as the screen
    lv_obj_add_event_cb(stage.root(), [](lv_event_t *e) { delete static_cast<Player *>(lv_event_get_user_data(e)); }, LV_EVENT_DELETE, player);
    player->screen = now_playing(stage.root(), {.title = tracks[0].title, .artist = tracks[0].artist, .seconds = tracks[0].seconds, .at = player->at,
                                                .on_seek = [player](float at) { player->at = at; },
                                                .transport = {.playing = true, .on_previous = [player] { player->go(-1); }, .on_next = [player] { player->go(1); },
                                                              .on_play = [player](bool on) { player->playing = on; }}});
    every(player->screen->obj(), 1000, [player] {
        if (player->playing && player->screen) {
            if (++player->at > tracks[player->track].seconds) {
                player->go(1);
            } else {
                player->screen->set_at(player->at);
            }
        }
    });
}

void long_list(Stage &stage)
{
    const Ref<Stage> here(&stage);
    list(stage.root(), {.title = "5000 songs", .id = "songs", .count = 5000,
                        .item = [](int i) { return ListItem{.id = "song-" + std::to_string(i + 1), .label = "Song " + std::to_string(i + 1), .detail = i % 3 ? "" : "The Lanterns"}; },
                        .on_pick = [here](int i) { toast(*here, {.text = "Song " + std::to_string(i + 1), .icon = &icons::play, .tone = Tone::Primary}); }});
}

struct Category {
    const char *name, *detail;
    const Icon *icon;
    void (*build)(Stage &);
};
const Category CATEGORIES[] = {
    {"Buttons", "And icon buttons", &icons::plus, buttons},
    {"Switches", "Checkboxes, radio, chips", &icons::power, switches},
    {"Choices", "Select, menus, tabs, wheel", &icons::menu, choices},
    {"Values", "Sliders, number, rating", &icons::settings, sliders},
    {"Dial", "Fills the screen", &icons::flame, thermostat},
    {"Figures", "Charts, gauge, progress", &icons::info, figures},
    {"Cards and rows", "Lists, badges, avatars", &icons::grid, rows},
    {"Where things are", "Steps, timeline, table", &icons::check, stories},
    {"Messages", "Dialog, sheet, toast", &icons::bell, messages},
    {"Keypad", "For codes", &icons::lock, code},
    {"Time and day", "Wheels and a calendar", &icons::clock, time_and_day},
    {"Colour", "Hue and lightness", &icons::drop, color},
    {"Pages", "Swipe or turn", &icons::repeat, pages},
    {"Music", "Now playing", &icons::music, music},
    {"Long list", "5000 items", &icons::search, long_list},
};

} // namespace

constexpr int BACK_SIZE = 52;

int Gallery::count()
{
    return static_cast<int>(sizeof(CATEGORIES) / sizeof(CATEGORIES[0]));
}

Gallery::Gallery(lv_obj_t *screen, const Fonts &fonts, Settings settings, int inset_top)
    : _screen(screen), _cap(plain(screen)), _back(plain(screen)), _fonts(fonts), _settings(settings), _inset_top(inset_top)
{
    lv_obj_set_size(_cap, 466, inset_top - 6);
    lv_obj_set_style_bg_color(_cap, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(_cap, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_remove_flag(_cap, LV_OBJ_FLAG_CLICKABLE);
    style_cap();
    lv_obj_set_size(_back, BACK_SIZE, BACK_SIZE);
    lv_obj_set_style_radius(_back, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    _back_stage = Stage::create(_back, theme(0));
    const Ref<Button> button = icon_button(_back, icons::chevron_left, "Back", [this] { back(); });
    lv_obj_center(button->obj());
    std::vector<ListItem> items;
    for (const Category &one : CATEGORIES) {
        items.push_back({.label = one.name, .detail = one.detail, .icon = one.icon, .tone = Tone::Primary});
    }
    list(add_level().root, "Kit", std::move(items), [this](int i) { open(i); });
}

// What is on the screen calls this, so it goes too, if it is still there
Gallery::~Gallery()
{
    if (_menu) {
        lv_obj_clean(_menu->root());
    }
    if (_back_stage) {
        lv_obj_delete(_back);
    }
    for (size_t i = _levels.size(); i-- > 0;) {
        if (_levels[i].stage) {
            lv_obj_delete(_levels[i].root);
        }
    }
}

Theme Gallery::theme(int inset_top) const
{
    Theme theme = {Skins::at(_settings.skin), Metrics::of(466, 466, true), _fonts, {}};
    theme.metrics.inset_top = static_cast<int16_t>(inset_top);
    theme.metrics.animate = _settings.animate;
    return theme;
}

Gallery::Level &Gallery::add_level()
{
    lv_obj_t *root = plain(_screen);
    lv_obj_set_size(root, 466, 466);
    lv_obj_add_flag(root, LV_OBJ_FLAG_CLICKABLE);       // So that taps don't reach what it covers
    _levels.push_back({root, Stage::create(root, theme(_inset_top))});
    lv_obj_move_to_index(_cap, -1);
    place_back();
    return _levels.back();
}

void Gallery::open(int category)
{
    if (_levels.size() == 1 && category >= 0 && category < count()) {
        CATEGORIES[category].build(*add_level().stage);
    }
}

void Gallery::turn(int steps)
{
    stage()->turn(steps);
}

void Gallery::press()
{
    stage()->press();
}

bool Gallery::back()
{
    if (stage()->back()) {
        return true;
    }
    if (_levels.size() == 1) {
        return false;
    }
    lv_obj_t *root = _levels.back().root;
    _levels.pop_back();
    lv_obj_delete(root);
    place_back();
    return true;
}

// The device has no gesture for it. On a round screen the corner is beside the title.
void Gallery::place_back()
{
    lv_obj_set_flag(_back, LV_OBJ_FLAG_HIDDEN, _levels.size() < 2);
    lv_obj_set_pos(_back, 70, _inset_top + 4);
    lv_obj_move_to_index(_back, -1);
}

// The device writes the time in white, which wouldn't show on a light skin
void Gallery::style_cap()
{
    lv_obj_set_flag(_cap, LV_OBJ_FLAG_HIDDEN, contrast(Skins::at(_settings.skin).colors.background.color, 0xFFFFFF) > 4.5f);
}

void Gallery::restyle()
{
    style_cap();
    _back_stage->set_theme(theme(0));
    for (const Level &level : _levels) {
        level.stage->set_theme(theme(_inset_top));
    }
}

// --- What others see ----------------------------------------------------------------------------------------------

void Gallery::show_semantics()
{
    if (_semantics || _levels.size() > 2) {
        return;
    }
    Registry &shown = stage()->registry();
    _semantics = page(add_level().root, {.title = "Others see"});
    list_semantics();
    shown.on_change([this] { list_semantics(); });
}

void Gallery::list_semantics()
{
    if (!_semantics) {
        return;
    }
    const Ref<Stage> below = _levels[_levels.size() - 2].stage;
    const std::vector<Affordance> all = words::without_options(below->registry().list());
    bool same = all.size() == _rows.size();
    for (size_t i = 0; same && i < all.size(); i++) {
        same = all[i].id == _rows[i].first && _rows[i].second;
    }
    if (same) {
        for (size_t i = 0; i < all.size(); i++) {
            _rows[i].second->set_label(all[i].label.empty() ? all[i].id : all[i].label);
            _rows[i].second->set_detail(words::about(all[i]));
        }
        return;
    }
    // Something came or went. Stay on what had the focus, if it is still there.
    std::string focused;
    for (const auto &[id, row] : _rows) {
        if (row && row.get() == stage()->focused()) {
            focused = id;
        }
    }
    _rows.clear();
    lv_obj_t *in = _semantics->content();
    lv_obj_clean(in);
    if (all.empty()) {
        text(in, {.text = "Nothing to use on this page.", .muted = true});
    }
    lv_obj_t *box = all.empty() ? nullptr : card(in, {.flush = true})->content();
    for (const Affordance &one : all) {
        const Ref<Row> row = kit::row(box, {.label = one.label.empty() ? one.id : one.label, .detail = words::about(one), .id = one.id, .on_press = [below, id = one.id] {
            if (!below) {
                return;
            }
            const std::vector<Affordance> now = below->registry().list();
            for (const Affordance &found : now) {
                if (found.id == id) {
                    below->registry().operate(id, words::next(found, now));
                    return;
                }
            }
        }});
        _rows.emplace_back(one.id, row);
        if (one.id == focused) {
            stage()->turn_to(row.get(), 0);
        }
    }
}

// --- The menu -----------------------------------------------------------------------------------------------------

void Gallery::fill_menu(lv_obj_t *root, int inset_top)
{
    _menu = Stage::create(root, theme(inset_top));
    lv_obj_t *in = page(root)->content();
    if (!_semantics) {
        row(in, {.label = "What others see", .icon = &icons::eye, .trailing = Trailing::Chevron, .on_press = [this] {
            show_semantics();
            if (on_menu_done) {
                on_menu_done();
            }
        }});
    }
    std::vector<Choice> skins;
    for (int i = 0; i < Skins::COUNT; i++) {
        skins.push_back({"", Skins::at(i).name});
    }
    section(in, "Skin");
    radio(in, {.label = "Skin", .choices = std::move(skins), .chosen = _settings.skin, .on_change = [this, inset_top](int i) {
        _settings.skin = i;
        restyle();
        _menu->set_theme(theme(inset_top));
        if (on_change) {
            on_change(_settings);
        }
    }});
    toggle(in, {.label = "Animations", .on = _settings.animate, .width = FILL, .on_change = [this, inset_top](bool on) {
        _settings.animate = on;
        restyle();
        _menu->set_theme(theme(inset_top));
        if (on_change) {
            on_change(_settings);
        }
    }});
}

void Gallery::turn_menu(int steps)
{
    if (_menu) {
        _menu->turn(steps);
    }
}
