#include <furi.h>
#include <gui/gui.h>
#include <gui/elements.h>
#include <gui/view.h>
#include <gui/view_dispatcher.h>
#include <gui/modules/submenu.h>
#include <dialogs/dialogs.h>
#include <notification/notification.h>
#include <notification/notification_messages.h>
#include <storage/storage.h>
#include <fw_ota/fw_custom_bin.h>
#include <fw_ota/fw_dualboot.h>
#include <assets_icons.h>

#include <stdio.h>
#include <string.h>

typedef enum {
    DualBootViewSubmenu = 0,
    DualBootViewProgress = 1,
} DualBootView;

typedef enum {
    DualBootMenuBootOta1 = 0,
    DualBootMenuFlashCustom = 1,
} DualBootMenuIndex;

typedef enum {
    DualBootEventFlashDone = 100,
} DualBootCustomEvent;

typedef struct {
    char title[40];
    uint8_t percent;
    bool finished;
    bool success;
    char err[128];
} DualBootProgressModel;

typedef struct {
    ViewDispatcher* dispatcher;
    DialogsApp* dialogs;
    Storage* storage;
    NotificationApp* notification;
    Submenu* submenu;
    View* progress_view;

    FwCustomBinInfo ota1_info;
    char primary_label[48];

    FuriThread* flash_thread;
    FuriString* pending_path;
    FwCustomBinInfo pending_info;
    volatile uint8_t flash_percent;
    uint8_t shown_percent;
    volatile bool flash_running;
    volatile bool flash_success;
    char flash_err[128];
} DualBootApp;

static const NotificationSequence seq_backlight_on = {
    &message_display_backlight_enforce_on,
    NULL,
};

static const NotificationSequence seq_backlight_auto = {
    &message_display_backlight_enforce_auto,
    NULL,
};

static uint32_t exit_app(void* context) {
    UNUSED(context);
    return VIEW_NONE;
}

static void boot_secondary(DualBootApp* app);
static void start_flash_custom(DualBootApp* app);

static void menu_cb(void* context, uint32_t index) {
    DualBootApp* app = context;
    if(index == DualBootMenuBootOta1) {
        boot_secondary(app);
    } else if(index == DualBootMenuFlashCustom) {
        start_flash_custom(app);
    }
}

static void refresh_menu(DualBootApp* app) {
    fw_custom_bin_get_ota1_info(&app->ota1_info);
    submenu_reset(app->submenu);
    submenu_set_header(app->submenu, "Dual Boot:");

    if(app->ota1_info.valid && app->ota1_info.is_bruce) {
        snprintf(app->primary_label, sizeof(app->primary_label), "Bruce (ota_1)");
    } else if(app->ota1_info.valid) {
        snprintf(
            app->primary_label,
            sizeof(app->primary_label),
            "Boot: %.28s",
            app->ota1_info.project_name);
    } else {
        snprintf(app->primary_label, sizeof(app->primary_label), "ota_1 (Empty)");
    }

    submenu_add_item(app->submenu, app->primary_label, DualBootMenuBootOta1, menu_cb, app);
    submenu_add_item(app->submenu, "Flash Custom .bin", DualBootMenuFlashCustom, menu_cb, app);
}

static void boot_secondary(DualBootApp* app) {
    char error[128];
    if(!fw_custom_bin_get_ota1_info(&app->ota1_info) || !app->ota1_info.valid) {
        dialog_message_show_storage_error(app->dialogs, "No valid firmware\nin ota_1.\nUse Flash Custom .bin.");
        return;
    }

    if(app->ota1_info.is_bruce) {
        if(!fw_dualboot_check(error, sizeof(error))) {
            dialog_message_show_storage_error(app->dialogs, error);
            return;
        }
        DialogMessage* message = dialog_message_alloc();
        dialog_message_set_header(message, "Start Bruce?", 64, 1, AlignCenter, AlignTop);
        dialog_message_set_text(message, "SD files: /bruce", 64, 28, AlignCenter, AlignCenter);
        dialog_message_set_buttons(message, "Cancel", "Start", NULL);
        DialogMessageButton choice = dialog_message_show(app->dialogs, message);
        dialog_message_free(message);
        if(choice == DialogMessageButtonCenter && !fw_dualboot_start_bruce(error, sizeof(error))) {
            dialog_message_show_storage_error(app->dialogs, error);
        }
        return;
    }

    char body[128];
    snprintf(
        body,
        sizeof(body),
        "%.28s %.16s\nReturn: Reset or flash\n0xBF0000 otadata",
        app->ota1_info.project_name,
        app->ota1_info.version);
    DialogMessage* message = dialog_message_alloc();
    dialog_message_set_header(message, "Boot Custom FW?", 64, 1, AlignCenter, AlignTop);
    dialog_message_set_text(message, body, 64, 30, AlignCenter, AlignCenter);
    dialog_message_set_buttons(message, "Cancel", "Boot", NULL);
    DialogMessageButton choice = dialog_message_show(app->dialogs, message);
    dialog_message_free(message);
    if(choice == DialogMessageButtonCenter && !fw_custom_bin_boot_ota1(error, sizeof(error))) {
        dialog_message_show_storage_error(app->dialogs, error);
    }
}

static void flash_progress_cb(uint32_t bytes_done, uint32_t bytes_total, void* ctx) {
    DualBootApp* app = ctx;
    if(!bytes_total) return;
    uint32_t pct = (uint32_t)(((uint64_t)bytes_done * 100ULL) / bytes_total);
    if(pct > 100) pct = 100;
    app->flash_percent = (uint8_t)pct;
}

static int32_t flash_thread_worker(void* context) {
    DualBootApp* app = context;
    char err[128] = {0};
    bool ok = fw_custom_bin_flash_ota1(
        furi_string_get_cstr(app->pending_path),
        flash_progress_cb,
        app,
        err,
        sizeof(err));
    app->flash_success = ok;
    if(!ok) {
        snprintf(app->flash_err, sizeof(app->flash_err), "%s", err[0] ? err : "Flash failed.");
    }
    app->flash_running = false;
    view_dispatcher_send_custom_event(app->dispatcher, DualBootEventFlashDone);
    return 0;
}

static void progress_draw(Canvas* canvas, void* _model) {
    DualBootProgressModel* m = _model;
    canvas_clear(canvas);
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str_aligned(canvas, 64, 10, AlignCenter, AlignBottom, "FLASHING OTA_1");
    canvas_draw_line(canvas, 0, 13, 127, 13);

    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str_aligned(canvas, 64, 27, AlignCenter, AlignBottom, m->title);

    char ptxt[8];
    snprintf(ptxt, sizeof(ptxt), "%u%%", m->percent);
    float p = m->percent > 100 ? 1.0f : (float)m->percent / 100.0f;
    elements_progress_bar_with_text(canvas, 4, 32, 120, p, ptxt);

    canvas_draw_str_aligned(
        canvas,
        64,
        56,
        AlignCenter,
        AlignBottom,
        m->finished ? "Done!" : "Do not power off");
}

static bool progress_input(InputEvent* event, void* context) {
    UNUSED(event);
    UNUSED(context);
    return true;
}

static void start_flash_custom(DualBootApp* app) {
    FuriString* file_path = furi_string_alloc();
    if(storage_common_stat(app->storage, "/ext/bins", NULL) == FSE_OK) {
        furi_string_set(file_path, "/ext/bins");
    } else {
        furi_string_set(file_path, "/ext");
    }

    const DialogsFileBrowserOptions browser_options = {
        .extension = ".bin",
        .skip_assets = true,
        .icon = &I_unknown_10px,
        .hide_ext = false,
        .base_path = "/ext",
    };

    bool picked = dialog_file_browser_show(app->dialogs, file_path, file_path, &browser_options);
    if(!picked) {
        furi_string_free(file_path);
        return;
    }

    char err[128] = {0};
    FwCustomBinInfo info;
    if(!fw_custom_bin_inspect_file(furi_string_get_cstr(file_path), &info, err, sizeof(err))) {
        furi_string_free(file_path);
        dialog_message_show_storage_error(app->dialogs, err);
        return;
    }

    char msg[128];
    snprintf(
        msg,
        sizeof(msg),
        "%.28s %.16s\nSize: %lu KB\nMomentum stays safe.",
        info.project_name,
        info.version,
        (unsigned long)((info.size + 1023U) / 1024U));
    DialogMessage* confirm = dialog_message_alloc();
    dialog_message_set_header(confirm, "Flash to ota_1?", 64, 1, AlignCenter, AlignTop);
    dialog_message_set_text(confirm, msg, 64, 30, AlignCenter, AlignCenter);
    dialog_message_set_buttons(confirm, "Cancel", "Flash", NULL);
    DialogMessageButton choice = dialog_message_show(app->dialogs, confirm);
    dialog_message_free(confirm);

    if(choice != DialogMessageButtonCenter) {
        furi_string_free(file_path);
        return;
    }

    furi_string_set(app->pending_path, file_path);
    furi_string_free(file_path);
    app->pending_info = info;
    app->flash_percent = 0;
    app->shown_percent = 0;
    app->flash_success = false;
    app->flash_err[0] = '\0';
    app->flash_running = true;

    with_view_model(
        app->progress_view,
        DualBootProgressModel * m,
        {
            snprintf(m->title, sizeof(m->title), "%.30s", app->pending_info.project_name);
            m->percent = 0;
            m->finished = false;
        },
        true);

    notification_message(app->notification, &seq_backlight_on);
    view_dispatcher_switch_to_view(app->dispatcher, DualBootViewProgress);

    app->flash_thread = furi_thread_alloc_ex("DualBootFlash", 4096, flash_thread_worker, app);
    furi_thread_start(app->flash_thread);
}

static bool custom_event_cb(void* context, uint32_t event) {
    DualBootApp* app = context;
    if(event == DualBootEventFlashDone) {
        if(app->flash_thread) {
            furi_thread_join(app->flash_thread);
            furi_thread_free(app->flash_thread);
            app->flash_thread = NULL;
        }
        notification_message(app->notification, &seq_backlight_auto);

        refresh_menu(app);
        view_dispatcher_switch_to_view(app->dispatcher, DualBootViewSubmenu);

        if(!app->flash_success) {
            dialog_message_show_storage_error(app->dialogs, app->flash_err);
        } else {
            char msg[96];
            snprintf(
                msg,
                sizeof(msg),
                "%.28s %.16s\ninstalled in ota_1.",
                app->pending_info.project_name,
                app->pending_info.version);
            DialogMessage* done = dialog_message_alloc();
            dialog_message_set_header(done, "Flash Complete!", 64, 1, AlignCenter, AlignTop);
            dialog_message_set_text(done, msg, 64, 28, AlignCenter, AlignCenter);
            dialog_message_set_buttons(done, "Later", "Boot", NULL);
            DialogMessageButton choice = dialog_message_show(app->dialogs, done);
            dialog_message_free(done);
            if(choice == DialogMessageButtonCenter) {
                char boot_err[128];
                if(!fw_custom_bin_boot_ota1(boot_err, sizeof(boot_err))) {
                    dialog_message_show_storage_error(app->dialogs, boot_err);
                }
            }
        }
        return true;
    }
    return false;
}

static void tick_event_cb(void* context) {
    DualBootApp* app = context;
    if(!app->flash_running) return;
    uint8_t pct = app->flash_percent;
    if(pct == app->shown_percent) return;
    app->shown_percent = pct;
    with_view_model(
        app->progress_view,
        DualBootProgressModel * m,
        { m->percent = pct; },
        true);
}

int32_t dualboot_settings_app(void* context) {
    UNUSED(context);
    DualBootApp app = {
        .dispatcher = view_dispatcher_alloc(),
        .dialogs = furi_record_open(RECORD_DIALOGS),
        .storage = furi_record_open(RECORD_STORAGE),
        .notification = furi_record_open(RECORD_NOTIFICATION),
        .submenu = submenu_alloc(),
        .progress_view = view_alloc(),
        .pending_path = furi_string_alloc(),
    };
    Gui* gui = furi_record_open(RECORD_GUI);

    view_allocate_model(app.progress_view, ViewModelTypeLocking, sizeof(DualBootProgressModel));
    view_set_draw_callback(app.progress_view, progress_draw);
    view_set_input_callback(app.progress_view, progress_input);

    refresh_menu(&app);

    view_set_previous_callback(submenu_get_view(app.submenu), exit_app);
    view_dispatcher_set_event_callback_context(app.dispatcher, &app);
    view_dispatcher_set_custom_event_callback(app.dispatcher, custom_event_cb);
    view_dispatcher_set_tick_event_callback(app.dispatcher, tick_event_cb, 100);

    view_dispatcher_add_view(app.dispatcher, DualBootViewSubmenu, submenu_get_view(app.submenu));
    view_dispatcher_add_view(app.dispatcher, DualBootViewProgress, app.progress_view);
    view_dispatcher_attach_to_gui(app.dispatcher, gui, ViewDispatcherTypeFullscreen);
    view_dispatcher_switch_to_view(app.dispatcher, DualBootViewSubmenu);
    view_dispatcher_run(app.dispatcher);

    if(app.flash_thread) {
        furi_thread_join(app.flash_thread);
        furi_thread_free(app.flash_thread);
    }

    view_dispatcher_remove_view(app.dispatcher, DualBootViewSubmenu);
    view_dispatcher_remove_view(app.dispatcher, DualBootViewProgress);
    submenu_free(app.submenu);
    view_free(app.progress_view);
    furi_string_free(app.pending_path);
    view_dispatcher_free(app.dispatcher);
    furi_record_close(RECORD_NOTIFICATION);
    furi_record_close(RECORD_STORAGE);
    furi_record_close(RECORD_DIALOGS);
    furi_record_close(RECORD_GUI);
    return 0;
}
