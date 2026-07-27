#include <Arduino.h>
#include <Config_All.h>
#include <app/AppOliwka.h>

AppOliwka app;

void setup() {
  app.setup();
}

void loop() {
  app.loop();
}
