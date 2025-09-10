#include "display_manager.h"
#include <MD_MAX72xx.h>
#include <MD_Parola.h>
#include <SPI.h>

// =========================
// Dot Matrix Config
// =========================
#define HARDWARE_TYPE MD_MAX72XX::FC16_HW
#define MAX_DEVICES 16 // Number of 8x8 modules
#define CLK_PIN D5     // or SCK
#define DATA_PIN D7    // or MOSI
#define CS_PIN D8      // or SS

MD_Parola parola = MD_Parola(HARDWARE_TYPE, CS_PIN, MAX_DEVICES);

void setupDisplay() {
  parola.begin();
  parola.displayClear();
}

void handleDisplay() {
  if (parola.displayAnimate()) {
    parola.displayReset();
  }
}

void displayMessage(const char *message) {
  // parola.displayScroll(message, PA_CENTER, PA_PRINT, 100);
  // parola.displayText(message, PA_CENTER, 4, PA_PRINT, 100, );

  parola.displayText(message,
                     PA_CENTER,   // alignment
                     0,           // speed (ignored for PA_PRINT)
                     0,           // pause (ignored for PA_PRINT)
                     PA_PRINT,    // entry effect (print)
                     PA_NO_EFFECT // exit effect
  );
  parola.displayAnimate(); // render immediately for PA_PRINT
}
