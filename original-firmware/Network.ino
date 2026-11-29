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
  Serial1.println(command);
  ESPwait(stopstr, timeout_secs);
  delay(250);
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

void MsgRead()
{
  uint8_t i;
  // New bytes available to process?
  while (Serial1.available() > 0) {
    // We rotate the Buffer (we could implement a ring buffer in future)
    for (i = 0; i < (MSGMAXLEN-1); i++) {
      MsgBuffer[i] = MsgBuffer[i+1];
    }
    MsgBuffer[MSGMAXLEN-1] = (unsigned char)Serial1.read();
    //SerialUSB.print((char)MsgBuffer[MSGMAXLEN-1]);

    // Message J5CS : Change speed camera slider + 4 params ()
    if ((char(MsgBuffer[0]) == 'J') && (char(MsgBuffer[1]) == '5') && (char(MsgBuffer[2]) == 'C') && (char(MsgBuffer[3]) == 'S')) {
      SerialUSB.println("->MSG: J5CS:");
      CameraSpeed = ExtractParamInt4b(16);
      CameraSpeed = pow(CameraSpeed,3.0)/1000; // from 0 to 1000 exponential correction
      oldCameraSliderState = CameraSliderState;
      CameraSliderState=5;
      newMessage=1;
    }
    
    // Message J4CS : Continue with delay camera slider + 4 params ()
    if ((char(MsgBuffer[0]) == 'J') && (char(MsgBuffer[1]) == '4') && (char(MsgBuffer[2]) == 'C') && (char(MsgBuffer[3]) == 'S')) {
      SerialUSB.println("->MSG: J4CS:");
      CameraSpeed = ExtractParamInt4b(16);
      CameraSpeed = pow(CameraSpeed,3.0)/1000; // from 0 to 1000 exponential correction
      if (ExtractParamInt4b(4)>0)
        {
        SliderSize = ExtractParamInt4b(4);
        ObjectDistance = ExtractParamInt4b(8);
        ObjectPosition = ExtractParamInt4b(12);
        }
      oldCameraSliderState = CameraSliderState;
      CameraSliderState=4;
      newMessage=1;
    }

    // Message J3CS : Start from init with delay camera slider + 4 params ()
    if ((char(MsgBuffer[0]) == 'J') && (char(MsgBuffer[1]) == '3') && (char(MsgBuffer[2]) == 'C') && (char(MsgBuffer[3]) == 'S')) {
      SerialUSB.println("->MSG: J3CS:");
      CameraSpeed = ExtractParamInt4b(16);
      CameraSpeed = pow(CameraSpeed,3.0)/1000; // from 0 to 1000 exponential correction
      if (ExtractParamInt4b(4)>0)
        {
        SliderSize = ExtractParamInt4b(4);
        ObjectDistance = ExtractParamInt4b(8);
        ObjectPosition = ExtractParamInt4b(12);
        }
      oldCameraSliderState = CameraSliderState;
      CameraSliderState=3;
      newMessage=1;
    }

    // Message J2CS : Continue camera slider + 4 params ()
    if ((char(MsgBuffer[0]) == 'J') && (char(MsgBuffer[1]) == '2') && (char(MsgBuffer[2]) == 'C') && (char(MsgBuffer[3]) == 'S')) {
      SerialUSB.println("->MSG: J2CS:");
      CameraSpeed = ExtractParamInt4b(16);
      CameraSpeed = pow(CameraSpeed,3.0)/1000; // from 0 to 1000 exponential correction
      if (ExtractParamInt4b(4)>0)
        {
        SliderSize = ExtractParamInt4b(4);
        ObjectDistance = ExtractParamInt4b(8);
        ObjectPosition = ExtractParamInt4b(12);
        }
      oldCameraSliderState = CameraSliderState;
      CameraSliderState=2;
      newMessage=1;
    }
    
    // Message J1CS : Start from init camera slider + 4 params ()
    if ((char(MsgBuffer[0]) == 'J') && (char(MsgBuffer[1]) == '1') && (char(MsgBuffer[2]) == 'C') && (char(MsgBuffer[3]) == 'S')) {
      SerialUSB.println("->MSG: J1CS:");
      CameraSpeed = ExtractParamInt4b(16);
      CameraSpeed = pow(CameraSpeed,3.0)/1000; // from 0 to 1000 exponential correction
      if (ExtractParamInt4b(4)>0)
        {
        SliderSize = ExtractParamInt4b(4);
        ObjectDistance = ExtractParamInt4b(8);
        ObjectPosition = ExtractParamInt4b(12);
        }
      //SerialUSB.println(SliderSize);
      //SerialUSB.println(ObjectDistance);
      //SerialUSB.println(ObjectPosition);
      //SerialUSB.println(CameraSpeed);
      oldCameraSliderState = CameraSliderState;
      CameraSliderState=1;
      newMessage=1;
    }

    // Message J0CS: STOP
    if ((char(MsgBuffer[0]) == 'J') && (char(MsgBuffer[1]) == '0') && (char(MsgBuffer[2]) == 'C') && (char(MsgBuffer[3]) == 'S')) {
      SerialUSB.println("->MSG: J0CS");
      oldCameraSliderState = CameraSliderState;
      CameraSliderState=0;
      newMessage=1;
    }
  }
}
