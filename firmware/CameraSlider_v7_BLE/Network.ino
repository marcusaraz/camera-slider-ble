// JJROBOTS
// License: GPL v2
// Network functions (ESP module)
// And message functions (messages from the APP)

int ESPwait(String stopstr, int timeout_secs)
{
  String response;
  bool found = false;
  char c;
  long timer_init;
  long timer;

  timer_init = millis();
  while (!found) {
    timer = millis();
    if (((timer - timer_init) / 1000) > timeout_secs) { // Timeout?
      SerialUSB.println("!Timeout!");
      return 0;  // timeout
    }
    if (Serial1.available()) {
      c = Serial1.read();
      SerialUSB.print(c);
      response += c;
      if (response.endsWith(stopstr)) {
        found = true;
        delay(10);
        Serial1.flush();
        SerialUSB.println();
      }
    } // end Serial1_available()
  } // end while (!found)
  return 1;
}

// getMacAddress from ESP wifi module
int ESPgetMac()
{
  char c1, c2;
  bool timeout = false;
  long timer_init;
  long timer;
  uint8_t state = 0;
  uint8_t index = 0;

  timer_init = millis();
  while (!timeout) {
    timer = millis();
    if (((timer - timer_init) / 1000) > 5) // Timeout?
      timeout = true;
    if (Serial1.available()) {
      c2 = c1;
      c1 = Serial1.read();
      SerialUSB.print(c1);
      switch (state) {
        case 0:
          if (c1 == ':')
            state = 1;
          break;
        case 1:
          if (c1 == '\r') {
            MAC.toUpperCase();
            state = 2;
          }
          else {
            if ((c1 != '"') && (c1 != ':'))
              MAC += c1;  // Uppercase
          }
          break;
        case 2:
          if ((c2 == 'O') && (c1 == 'K')) {
            SerialUSB.println();
            Serial1.flush();
            return 1;  // Ok
          }
          break;
      } // end switch
    } // Serial_available
  } // while (!timeout)
  SerialUSB.println("!Timeout!");
  Serial1.flush();
  return -1;  // timeout
}

int ESPsendCommand(String command, String stopstr, int timeout_secs)
{
  int result;
  Serial1.println(command);
  result = ESPwait(stopstr, timeout_secs);
  delay(250);
  return result;
}

int32_t ExtractParamInt4b(uint8_t pos) {
  union {
    unsigned char Buff[4];
    int32_t d;
  } u;
  u.Buff[0] = (unsigned char)MsgBuffer[pos + 3];
  u.Buff[1] = (unsigned char)MsgBuffer[pos + 2];
  u.Buff[2] = (unsigned char)MsgBuffer[pos + 1];
  u.Buff[3] = (unsigned char)MsgBuffer[pos];
  return (u.d);
}

// Read the slider parameters of J1CS..J4CS messages (bytes 4..15)
void MsgReadParams()
{
  if (ExtractParamInt4b(4) > 0) {
    SliderSize = constrain(ExtractParamInt4b(4), ROBOT_MIN_RAIL, ROBOT_MAX_X);
    ObjectDistance = ExtractParamInt4b(8);
    if (ObjectDistance < 0)
      ObjectDistance = 0;
    ObjectPosition = ExtractParamInt4b(12);
  }
}

// Speed parameter (bytes 16..19): 0..100 from the APP => 0..1000 exponential correction
void MsgReadSpeed()
{
  int32_t s = constrain(ExtractParamInt4b(16), 0, 100);
  CameraSpeed = pow(s, 3.0) / 1000;
}

// Message format (20 bytes, same for Wi-Fi UDP and Bluetooth):
//   [0..3]  "J0CS".."J5CS"
//   [4..7]  rail length mm, [8..11] object-rail distance mm,
//   [12..15] object position mm, [16..19] speed 0..100   (int32 big endian)
// The buffer is a sliding window: a message is complete when its header reaches MsgBuffer[0]
void MsgProcessByte(uint8_t c)
{
  uint8_t i;
  for (i = 0; i < (MSGMAXLEN - 1); i++) {
    MsgBuffer[i] = MsgBuffer[i + 1];
  }
  MsgBuffer[MSGMAXLEN - 1] = c;

  if ((char(MsgBuffer[0]) != 'J') || (char(MsgBuffer[2]) != 'C') || (char(MsgBuffer[3]) != 'S'))
    return;

  char cmd = char(MsgBuffer[1]);
  switch (cmd) {
    case '5':  // Change speed (keeps the current state)
      SerialUSB.println("->MSG: J5CS:");
      MsgReadSpeed();
      speedUpdate = 1;
      break;
    case '1':  // Start from init
    case '2':  // Continue
    case '3':  // Start from init with delay
    case '4':  // Continue with delay
      SerialUSB.print("->MSG: J");
      SerialUSB.print(cmd);
      SerialUSB.println("CS:");
      MsgReadSpeed();
      MsgReadParams();
      oldCameraSliderState = CameraSliderState;
      CameraSliderState = cmd - '0';
      newMessage = 1;
      break;
    case '0':  // STOP
      SerialUSB.println("->MSG: J0CS");
      oldCameraSliderState = CameraSliderState;
      CameraSliderState = 0;
      newMessage = 1;
      break;
    default:
      return;
  }
  // Clear the header so the same message is never processed twice
  MsgBuffer[0] = 0;
}

void MsgRead()
{
  // Wi-Fi (ESP8266 transparent UDP) and Bluetooth (HM-10) use the same protocol
#if WIFI_ENABLED
  while (Serial1.available() > 0)
    MsgProcessByte((uint8_t)Serial1.read());
#endif
  while (BLESerial.available() > 0)
    MsgProcessByte((uint8_t)BLESerial.read());
}
