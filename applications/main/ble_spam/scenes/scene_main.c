#include "../ble_spam_app.h"
#include <btshim.h>
#include <loader/loader.h>
#include <wifi.h>

enum MainMenuIndex {
    MainMenuIndexBleSpam,
    MainMenuIndexBleWalk,
    MainMenuIndexBleAutoWalk,
    MainMenuIndexBleTracker,
    MainMenuIndexBleDetector,
    MainMenuIndexBleRaceDetector,
    MainMenuIndexBluetoothToggle,
};

static bool bluetooth_is_enabled(void) {
    Bt* bt = furi_record_open(RECORD_BT);
    BtSettings settings;
    bt_get_settings(bt, &settings);
    furi_record_close(RECORD_BT);
    return settings.enabled;
}

static void main_menu_callback(void* context, uint32_t index) {
    BleSpamApp* app = context;
    view_dispatcher_send_custom_event(app->view_dispatcher, index);
}

void ble_spam_scene_main_on_enter(void* context) {
    BleSpamApp* app = context;

    submenu_add_item(app->submenu, "Spam", MainMenuIndexBleSpam, main_menu_callback, app);
    submenu_add_item(app->submenu, "Walk", MainMenuIndexBleWalk, main_menu_callback, app);
    submenu_add_item(
        app->submenu, "Auto Walk", MainMenuIndexBleAutoWalk, main_menu_callback, app);
    submenu_add_item(
        app->submenu, "Tracker", MainMenuIndexBleTracker, main_menu_callback, app);
    submenu_add_item(
        app->submenu, "BLE Detector", MainMenuIndexBleDetector, main_menu_callback, app);
    submenu_add_item(
        app->submenu,
        "Airoha RACE",
        MainMenuIndexBleRaceDetector,
        main_menu_callback,
        app);
    submenu_add_item(
        app->submenu,
        bluetooth_is_enabled() ? "Disable Bluetooth" : "Enable Bluetooth",
        MainMenuIndexBluetoothToggle,
        main_menu_callback,
        app);

    view_dispatcher_switch_to_view(app->view_dispatcher, BleSpamViewSubmenu);
}

bool ble_spam_scene_main_on_event(void* context, SceneManagerEvent event) {
    BleSpamApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeCustom) {
        switch(event.event) {
        case MainMenuIndexBleSpam:
            scene_manager_next_scene(app->scene_manager, BleSpamSceneSpamMenu);
            consumed = true;
            break;
        case MainMenuIndexBleWalk:
            scene_manager_next_scene(app->scene_manager, BleSpamSceneWalkScan);
            consumed = true;
            break;
        case MainMenuIndexBleAutoWalk:
            scene_manager_next_scene(app->scene_manager, BleSpamSceneAutoWalk);
            consumed = true;
            break;
        case MainMenuIndexBleTracker:
            scene_manager_next_scene(app->scene_manager, BleSpamSceneTrackerScan);
            consumed = true;
            break;
        case MainMenuIndexBleDetector: {
            Loader* loader = furi_record_open(RECORD_LOADER);
            loader_enqueue_launch(loader, "BLE Detector", NULL, LoaderDeferredLaunchFlagGui);
            loader_enqueue_launch(loader, "Bluetooth", NULL, LoaderDeferredLaunchFlagGui);
            furi_record_close(RECORD_LOADER);
            scene_manager_stop(app->scene_manager);
            view_dispatcher_stop(app->view_dispatcher);
            consumed = true;
            break;
        }
        case MainMenuIndexBleRaceDetector:
            scene_manager_next_scene(app->scene_manager, BleSpamSceneRaceDetector);
            consumed = true;
            break;
        case MainMenuIndexBluetoothToggle: {
            const bool enabled = !bluetooth_is_enabled();
            if(enabled) {
                Wifi* wifi = furi_record_open(RECORD_WIFI);
                if(wifi_is_enabled(wifi)) wifi_disable(wifi);
                furi_record_close(RECORD_WIFI);
            }

            Bt* bt = furi_record_open(RECORD_BT);
            if(enabled) bt_start_stack(bt);
            BtSettings settings;
            bt_get_settings(bt, &settings);
            settings.enabled = enabled;
            bt_set_settings(bt, &settings);
            furi_record_close(RECORD_BT);

            ble_spam_scene_main_on_exit(app);
            ble_spam_scene_main_on_enter(app);
            consumed = true;
            break;
        }
        }
    }

    return consumed;
}

void ble_spam_scene_main_on_exit(void* context) {
    BleSpamApp* app = context;
    submenu_reset(app->submenu);
}
