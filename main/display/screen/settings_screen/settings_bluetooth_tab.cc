#include "settings_bluetooth_tab.h"

#include "bluetooth_screen/bluetooth_screen.h"

void SettingsBluetoothTab_Build(lv_obj_t* page) {
    BluetoothScreen::BuildInto(page);
}

void SettingsBluetoothTab_Reset() {
    // The settings shell calls OnDeactivated first when leaving the tab; only clear UI state here
    BluetoothScreen::ResetUi();
}

void SettingsBluetoothTab_OnActivated() {
    BluetoothScreen::OnActivated();
}

void SettingsBluetoothTab_OnDeactivated() {
    BluetoothScreen::OnDeactivated();
}
