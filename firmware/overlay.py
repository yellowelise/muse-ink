"""Install the M5Paper hooks in the pinned Muse Gadget SDK build copy."""
from pathlib import Path


def edit(name, old, new):
    path = Path("main") / name
    src = path.read_text()
    if new in src:
        return
    if src.count(old) != 1:
        raise RuntimeError(f"Unexpected SDK source in {name}: {old}")
    path.write_text(src.replace(old, new))


edit("CMakeLists.txt", '"app.c"', '"app.c" "ink.cpp"')
edit("CMakeLists.txt", 'set(GADGET_REQUIRES', 'set(GADGET_REQUIRES M5GFX esp_driver_gpio nvs_flash esp_netif')
edit("main.c", 'void app_main(void) {', '''#include "ink.h"
void app_main(void) {
    ink_hold();''')
edit("app.c", '#define WIFI_WITHOUT_PAIRING 0', '#define WIFI_WITHOUT_PAIRING 1 // Muse Ink also uses its own cloud before pairing')
edit("app.c", 'static cJSON *on_ws_command(', '#include "ink.h"\nstatic cJSON *on_ws_command(')
edit("app.c", '    if (strcmp(command, "device.list_vms") == 0) {', '''    if (ink_handles(command)) {
        cJSON *reply = ink_command(command, params);
        return reply ? reply : command_error("invalid_page", "Read device.guide. For a timer use display.timer with minutes 1-120.");
    }
    if (strcmp(command, "device.list_vms") == 0) {''')
edit("app.c", '    // Restore endpoints only after saved setup has been validated or repaired.', '''    // Restore endpoints only after saved setup has been validated or repaired.
    ink_start();''')
edit("noise_control.cpp", '    add_command(commands, "device.health",', '''#include "ink_register.inc"
    add_command(commands, "device.health",''')
edit("sdk_token_console.c", '    if (proxy_command(line)) return true;', '''    if (!strncmp(line, "ink_wifi=", 9)) {
        cJSON *args = cJSON_Parse(line + 9);
        cJSON *id = cJSON_GetObjectItem(args, "ssid");
        cJSON *pw = cJSON_GetObjectItem(args, "password");
        bool ok = cJSON_IsString(id) && cJSON_IsString(pw) && id->valuestring[0]
            && strlen(id->valuestring) <= 32 && strlen(pw->valuestring) <= 63
            && wifi_known_remember(id->valuestring, pw->valuestring,
                pw->valuestring[0] ? WIFI_KNOWN_AUTH_PSK : WIFI_KNOWN_AUTH_OPEN, 0);
        cJSON_Delete(args);
        puts(ok ? "@ink_wifi ok" : "@ink_wifi error");
        fflush(stdout);
        if (ok) muse_restart_soon(MUSE_RESTART_SETUP);
        return true;
    }
    if (proxy_command(line)) return true;''')

# GPIO38 has an external pull-up on the Paper and no internal pull-up.
edit("button.c", ".pull_up_en = GPIO_PULLUP_ENABLE,", ".pull_up_en = GPIO_PULLUP_DISABLE, // M5Paper GPIO38")
