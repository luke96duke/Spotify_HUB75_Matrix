#include <Arduino.h>

void setup() {
    Serial.begin(115200);
}

void loop() {
    Serial.print("ESP32 board probe | chip: ");
    Serial.print(ESP.getChipModel());
    Serial.print(" | revision: ");
    Serial.print(ESP.getChipRevision());
    Serial.print(" | flash bytes: ");
    Serial.print(ESP.getFlashChipSize());
    Serial.print(" | PSRAM bytes available: ");
    Serial.println(ESP.getPsramSize());
    delay(2000);
}
