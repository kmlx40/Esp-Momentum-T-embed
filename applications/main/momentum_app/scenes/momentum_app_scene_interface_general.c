#include "../momentum_app.h"

enum VarItemListIndex {
    VarItemListIndexScrollType,
    VarItemListIndexMidnightFormat,
};

void momentum_app_scene_interface_general_var_item_list_callback(void* context, uint32_t index) {
    MomentumApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, index);
}

static void momentum_app_scene_interface_general_scroll_marquee_changed(VariableItem* item) {
    MomentumApp* app = variable_item_get_context(item);
    bool value = variable_item_get_current_value_index(item);
    variable_item_set_current_value_text(item, value ? "Marquee" : "Standard");
    momentum_settings.scroll_marquee = value;
    app->save_settings = true;
}

static void momentum_app_scene_interface_general_midnight_format_changed(VariableItem* item) {
    MomentumApp* app = variable_item_get_context(item);
    bool value = variable_item_get_current_value_index(item);
    variable_item_set_current_value_text(item, value ? "00:XX" : "12:00");
    momentum_settings.midnight_format_00 = value;
    app->save_settings = true;
}

static void momentum_app_scene_interface_general_popup_overlay_changed(VariableItem* item) {
    MomentumApp* app = variable_item_get_context(item);
    bool value = variable_item_get_current_value_index(item);
    variable_item_set_current_value_text(item, value ? "ON" : "OFF");
    momentum_settings.popup_overlay = value;
    app->save_settings = true;
}

static const char* const boot_screen_names[BootScreenStyleCount] = {
    "Swirl",
    "Flipper",
};

static void momentum_app_scene_interface_general_boot_screen_changed(VariableItem* item) {
    MomentumApp* app = variable_item_get_context(item);
    uint8_t value = variable_item_get_current_value_index(item);
    if(value >= BootScreenStyleCount) value = BootScreenSwirl;
    variable_item_set_current_value_text(item, boot_screen_names[value]);
    momentum_settings.boot_screen = (BootScreenStyle)value;
    app->save_settings = true;
}

void momentum_app_scene_interface_general_on_enter(void* context) {
    MomentumApp* app = context;
    VariableItemList* var_item_list = app->var_item_list;
    VariableItem* item;

    item = variable_item_list_add(
        var_item_list,
        "Text Scroll",
        2,
        momentum_app_scene_interface_general_scroll_marquee_changed,
        app);
    variable_item_set_current_value_index(item, momentum_settings.scroll_marquee);
    variable_item_set_current_value_text(
        item, momentum_settings.scroll_marquee ? "Marquee" : "Standard");

    item = variable_item_list_add(
        var_item_list,
        "Clock Midnight Format",
        2,
        momentum_app_scene_interface_general_midnight_format_changed,
        app);
    variable_item_set_current_value_index(item, momentum_settings.midnight_format_00);
    variable_item_set_current_value_text(
        item, momentum_settings.midnight_format_00 ? "00:XX" : "12:XX");

    item = variable_item_list_add(
        var_item_list,
        "Popup Overlay",
        2,
        momentum_app_scene_interface_general_popup_overlay_changed,
        app);
    variable_item_set_current_value_index(item, momentum_settings.popup_overlay);
    variable_item_set_current_value_text(item, momentum_settings.popup_overlay ? "ON" : "OFF");

    item = variable_item_list_add(
        var_item_list,
        "Desktop Anim",
        BootScreenStyleCount,
        momentum_app_scene_interface_general_boot_screen_changed,
        app);
    const uint8_t boot_idx = (uint8_t)momentum_settings.boot_screen < BootScreenStyleCount ?
                                 (uint8_t)momentum_settings.boot_screen :
                                 0;
    variable_item_set_current_value_index(item, boot_idx);
    variable_item_set_current_value_text(item, boot_screen_names[boot_idx]);

    variable_item_list_set_enter_callback(
        var_item_list, momentum_app_scene_interface_general_var_item_list_callback, app);

    variable_item_list_set_selected_item(
        var_item_list,
        scene_manager_get_scene_state(app->scene_manager, MomentumAppSceneInterfaceGeneral));

    view_dispatcher_switch_to_view(app->view_dispatcher, MomentumAppViewVarItemList);
}

bool momentum_app_scene_interface_general_on_event(void* context, SceneManagerEvent event) {
    MomentumApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        scene_manager_set_scene_state(
            app->scene_manager, MomentumAppSceneInterfaceGeneral, event.event);
        consumed = true;
    }

    return consumed;
}

void momentum_app_scene_interface_general_on_exit(void* context) {
    MomentumApp* app = context;
    if(app->save_settings) {
        momentum_settings_save();
        app->save_settings = false;
    }
    variable_item_list_reset(app->var_item_list);
}
