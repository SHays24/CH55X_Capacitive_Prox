#include <TouchKey.h>
#include <WS2812.h>

#define LED_BUILTIN 33
#define NUM_LEDS 1
#define COLOR_PER_LEDS 3
#define NUM_BYTES (NUM_LEDS * COLOR_PER_LEDS)

#if NUM_BYTES > 255
#error "NUM_BYTES can not be larger than 255."
#endif

__xdata uint8_t ledData[NUM_BYTES];

// Pull library pointers using extern
extern volatile __xdata uint16_t touchRawValue[];
extern __xdata uint16_t touchBaseline[];

// Helper function to map distance strength (0 to 1023) directly to a Red -> Green -> Blue gradient
void get_distance_color(uint16_t dynamicValue, uint8_t *r, uint8_t *g, uint8_t *b) {
  if (dynamicValue < 512) {
    // Map first half (0 to 511) from Red to Green
    // As value goes up, Red drops and Green grows
    *r = 255 - (dynamicValue / 2);
    *g = dynamicValue / 2;
    *b = 0;
  } else {
    // Map second half (512 to 1023) from Green to Blue
    // As value goes up, Green drops and Blue grows
    uint16_t adjustedVal = dynamicValue - 512;
    *r = 0;
    *g = 255 - (adjustedVal / 2);
    *b = adjustedVal / 2;
  }
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  pinMode(14, OUTPUT); // Pin P1.4 for NeoPixel
  
  // Enable touch channels safely via the library (TIN2 disabled for P1.4 NeoPixel data line)
  TouchKey_begin((1 << 0) | (1 << 1) | (0 << 2) | (1 << 3) | (1 << 4) | (1 << 5)); 

  // Hyper-sensitive tuning parameters
  TouchKey_SetMaxHalfDelta(5);      
  TouchKey_SetNoiseHalfDelta(2);    
  TouchKey_SetNoiseCountLimit(10);  
  TouchKey_SetFilterDelayLimit(5);  
  TouchKey_SetTouchThreshold(25);   // Dropped very low to catch long-distance proximity
  TouchKey_SetReleaseThreshold(15); 

  // Initialize LED to off or your starting state
  set_pixel_for_GRB_LED(ledData, 0, 0, 0, 0);
  neopixel_show_P1_4(ledData, NUM_BYTES);
}

void loop() {
  uint16_t rawValueBuf = 0;
  uint16_t baselineBuf = 0;
  
  TouchKey_Process();
  uint8_t touchResult = TouchKey_Get();

  // Onboard LED indicator
  if (touchResult) {
    digitalWrite(LED_BUILTIN, HIGH);
  } else {
    digitalWrite(LED_BUILTIN, LOW);
  }

  // Safe data extraction from library memory blocks
  EA = 0;
  rawValueBuf = touchRawValue[1];  // Channel 1 = P1.1 (TIN1)
  baselineBuf = touchBaseline[1];
  EA = 1;

  // Read raw capacitance shift even if it hasn't officially breached the touch thresholds yet
  int16_t touchDelta = 0;
  if (rawValueBuf < baselineBuf) {
    touchDelta = baselineBuf - rawValueBuf;
  }

  // Check if your finger is close enough to register any reading shift
  if (touchDelta > 5) { 
    // Map the delta capacitance (proximity) directly to our 0-1023 gradient spectrum
    // Adjust the '100' value down if your finger has to press too hard to reach Blue
    int32_t mappedSpectrum = ((int32_t)touchDelta * 1023) / 120;
    
    if (mappedSpectrum > 1023) mappedSpectrum = 1023;
    if (mappedSpectrum < 0) mappedSpectrum = 0;
    
    uint8_t r, g, b;
    get_distance_color((uint16_t)mappedSpectrum, &r, &g, &b);
    set_pixel_for_GRB_LED(ledData, 0, r, g, b);
  }
  // No 'else' statement means when touchDelta drops to 0, it freezes on its last known color calculation

  // Refresh hardware output on P1.4
  neopixel_show_P1_4(ledData, NUM_BYTES);
  
  delay(15); 
}
