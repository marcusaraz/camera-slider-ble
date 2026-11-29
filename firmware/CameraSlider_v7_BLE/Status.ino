// Status telemetry (Bluetooth and Wi-Fi) and delayed start countdown

// Status line sent to the APP over BLE and over Wi-Fi (UDP to TELEMETRY:2223, the first phone
// that joins the SLIDERxx network gets 192.168.4.2). Also readable on any BLE UART terminal:
//   S,<state>,<position mm>,<camera angle 0.1 deg>,<countdown s>,<rail length mm>\n
// state: 0=stopped, 1=moving, 2=stopping (decelerating), 3=countdown
void sendStatus()
{
  static unsigned long last_status = 0;
  unsigned long now = millis();
  uint8_t state;
  unsigned long period;
  int countdown = 0;
  char line[48];
  int len;

  if (countdown_active)
    state = 3;
  else if (move_motor && (CameraSliderState == 0))
    state = 2;
  else if (move_motor)
    state = 1;
  else
    state = 0;

  period = (state == 0) ? STATUS_PERIOD_IDLE : STATUS_PERIOD_MOVING;
  if ((now - last_status) < period)
    return;
  last_status = now;

  if (countdown_active) {
    long remaining = (long)(countdown_end - now);
    countdown = (remaining > 0) ? (remaining + 999) / 1000 : 0;
  }

  len = snprintf(line, sizeof(line), "S,%d,%ld,%ld,%d,%ld\n",
                 state,
                 long(position_M1 / X_AXIS_STEPS_PER_UNIT),
                 long(position_M2 * 10.0 / Y_AXIS_STEPS_PER_UNIT),
                 countdown,
                 long(SliderSize));
  if (len <= 0)
    return;
  if (len >= (int)sizeof(line))
    len = sizeof(line) - 1;

  BLESerial.write((const uint8_t *)line, len);
#if WIFI_ENABLED
  Serial1.write((const uint8_t *)line, len);  // ESP8266 in transparent UDP mode => one UDP packet
#endif
}

// Non-blocking delayed start (the original code used a 16 s blocking delay() loop,
// so a STOP could not be received during the countdown)
void countdownStart(uint8_t target)
{
  countdown_target = target;
  countdown_end = millis() + (unsigned long)DELAYED_START_SECONDS * 1000UL;
  countdown_active = true;
  SerialUSB.print(target == 1 ? "START FROM INIT WITH DELAY: " : "CONTINUE WITH DELAY: ");
  SerialUSB.println(DELAYED_START_SECONDS);
}

void countdownCancel()
{
  if (!countdown_active)
    return;
  countdown_active = false;
  digitalWrite(GREEN_LED, LOW);
  SerialUSB.println("Countdown cancelled");
}

// Call from loop(). When the countdown ends it starts the slider (state 1 or 2)
void countdownUpdate()
{
  if (!countdown_active)
    return;
  long remaining = (long)(countdown_end - millis());
  if (remaining > 0) {
    digitalWrite(GREEN_LED, ((remaining / 500) % 2) ? HIGH : LOW);  // Blink while counting down
    return;
  }
  countdown_active = false;
  oldCameraSliderState = 0;
  CameraSliderState = countdown_target;
  newMessage = 1;
}
