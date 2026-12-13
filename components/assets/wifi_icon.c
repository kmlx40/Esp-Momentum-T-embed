#include <assets_icons.h>
#include <icon_i.h>

/* 14x14 monochrome adaptation of the ESP32 Marauder logo by JustCallMeKoko.
 * Source: https://raw.githubusercontent.com/justcallmekoko/ESP32Marauder/master/pictures/marauder3L.jpg */
static const uint8_t wifi_icon_frame[] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xf8, 0x07, 0xf8,
    0x07, 0xf8, 0x03, 0x98, 0x01, 0x18, 0x03, 0x80, 0x01, 0xc0,
    0x01, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

static const uint8_t* const wifi_icon_frames[] = {wifi_icon_frame};

const Icon A_Wifi_14 = {
    .width = 14,
    .height = 14,
    .frame_count = 1,
    .frame_rate = 0,
    .frames = wifi_icon_frames,
};
