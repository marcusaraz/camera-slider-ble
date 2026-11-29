// JJRobots

// STEPPERS MOTOR CONTROL
// SPEED, ACCELERATION AND POSITION CONTROL using Arduino 16 bit Timer interrupts

// STEPPER MOTOR PINS 

// We control the speed of the motors with interrupts (Timer1 and Timer3) tested up to 32Khz.
// The position of the motor is controlled at 1Khz (in the main loop)

// MOTOR2
// TIMER 1 : TC3 interrupt :  STEPPER MOTOR SPEED CONTROL Y-AXIS 
void TC3_Handler (void) 
{
  TC3->COUNT16.INTFLAG.bit.MC0 = 1; // Interrupt reset
  if (dir_M2 == 0)
    return;
  REG_PORT_OUTSET0 = PORT_PA21; // STEP Motor2
  position_M2 += dir_M2;
  delayMicroseconds(1);
  REG_PORT_OUTCLR0 = PORT_PA21; // STEP Motor2
}

// MOTOR1
// Timer2 TC5 interrupt  :  STEPPER MOTOR SPEED CONTROL X-AXIS 
void TC5_Handler (void) 
{
  TC5->COUNT16.INTFLAG.bit.MC0 = 1; //don't change this, it's part of the timer code
  if (dir_M1 == 0)
    return;
  REG_PORT_OUTSET0 = PORT_PA15; // STEP Motor1
  position_M1 += dir_M1;
  delayMicroseconds(1);
  REG_PORT_OUTCLR0 = PORT_PA15; // STEP Motor1
}

// We use a ramp for acceleration and deceleration
// To calculate the point we should start to decelerate we use this formula:
// stop_position = actual_posicion + (actual_speed*actual_speed)/(2*max_deceleration)
// Input parameters:
//    target_position_x
//    target_speed_x
//    max_acceleration_x
void positionControl(long dt)
{
  //int16_t pos_stop;
  float temp;
  
  // X AXIS
  temp = (long)speed_M1 * speed_M1;
  temp = temp / (2000.0 * acceleration_M1);
  pos_stop_M1 = position_M1 + sign(speed_M1) * temp; // We calculate the stop position from the actual pos taking into account the acceleration
  if (target_position_M1 >= position_M1){ // Positive move
    if (pos_stop_M1 >= target_position_M1){  // Start decelerating?
      float overshoot = pos_stop_M1-target_position_M1;
      setMotorM1Speed(0, dt, overshoot/10.0);         // The deceleration ramp is done inside the setSpeed function
      }
    else
      setMotorM1Speed(target_speed_M1, dt,0);   // The aceleration ramp is done inside the setSpeed function
    
  }
  else{   // Negative move
    if (pos_stop_M1 <= target_position_M1){ // Start decelerating?
      float overshoot = target_position_M1-pos_stop_M1;
      setMotorM1Speed(0, dt, overshoot/10.0);
      }
    else
      setMotorM1Speed(-target_speed_M1, dt,0);
    
  }
}

// Predictive angle control with P control loop
void angleControl(long dt)
{
  float diff_angle;
  float control;
  float P=0.1;
  
  diff_angle = target_angle_M2 - target_angle_M2_old;
  target_speed_M2 = (1000000.0/float(dt))*diff_angle;

  // P control loop correction
  control = P*(target_angle_M2-float(position_M2));
  // We only apply control if we are not changing motor direction (we dont want oscilations)
  if (sign(target_speed_M2+control) == sign(CameraSliderDirection))
    target_speed_M2 += control;
  else    
    target_speed_M2 = 0;

  if (1==0){
    SerialUSB.print(position_M1);
    SerialUSB.print(" TA:");
    SerialUSB.print(target_angle_M2);
    SerialUSB.print(" P2:");
    SerialUSB.print(position_M2);
    SerialUSB.print(" D:");
    SerialUSB.print(diff_angle);
    SerialUSB.print(" C:");
    SerialUSB.print(control);
    SerialUSB.print(" TS:");
    SerialUSB.print(target_speed_M2*1000);
    SerialUSB.print(" S2:");
    SerialUSB.println(speed_M2);
    //SerialUSB.print("   ");
  }
  
  setMotorM2Speed(target_speed_M2, dt);
  //SerialUSB.print(position_x);
  //SerialUSB.print(" ");
  //SerialUSB.print("DA");
  //SerialUSB.print(control);
  //SerialUSB.print(" ");
  //SerialUSB.print(diff_angle);
  //SerialUSB.print(" ");
  //SerialUSB.println(target_speed_y);
  
  //setMotorM2Speed(control, dt);
}

// Speed could be positive or negative
void setMotorM1Speed(float tspeed, int32_t dt, float overshoot_comp)
{
  long timer_period;
  float accel;

  // Limit max speed
  tspeed = constrain(tspeed,-max_speed_M1,max_speed_M1);

  // We limit acceleration => speed ramp
  overshoot_comp = constrain(overshoot_comp,-10,10); 
  accel = ((acceleration_M1 * float(dt)) / 1000.0) + overshoot_comp;
  if (overshoot_comp!=0.0){
    SerialUSB.print(overshoot_comp);
    SerialUSB.print(" ");
    SerialUSB.println(accel);
  }
  if ((tspeed - speed_M1) > accel)
    speed_M1 += accel;
  else if ((speed_M1 - tspeed) > accel)
    speed_M1 -= accel;
  else
    speed_M1 = tspeed;

  // Force stop
 

  // Check if we need to change the direction pins
  if ((speed_M1 == 0) && (dir_M1 != 0)){
    dir_M1 = 0;
    robot_stopped=true;
    }
  else if ((speed_M1 > 0) && (dir_M1 != 1)) {
#ifdef INVERT_M1_AXIS 
    REG_PORT_OUTCLR0 = PORT_PA20;
#else
    REG_PORT_OUTSET0 = PORT_PA20;
#endif
    dir_M1 = 1;
    robot_stopped=false;
  }
  else if ((speed_M1 < 0) && (dir_M1 != -1)){
#ifdef INVERT_M1_AXIS 
    REG_PORT_OUTSET0 = PORT_PA20;
#else
    REG_PORT_OUTCLR0 = PORT_PA20;
#endif
    dir_M1 = -1;
    robot_stopped=false;
  }

  if (speed_M1 == 0)
    timer_period = MINIMUN_TIMER_PERIOD;
  else if (speed_M1 > 0)
    timer_period = 46875 / speed_M1; //3000000 / speed_M1;   // 3Mhz timer 
  else
    timer_period = 46875 / -speed_M1; //3000000 / -speed_M1;

  if (timer_period > MINIMUN_TIMER_PERIOD)   // Check for minimun speed (maximun period without overflow)
    timer_period = MINIMUN_TIMER_PERIOD;

  // Change timer
  TC5->COUNT16.CC[0].reg = (uint16_t) timer_period;
  while (TC5->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY); // wait for sync...
  
  // Check  if we need to reset the timer...
  if (TC5->COUNT16.COUNT.reg > (uint16_t)timer_period){
    TC5->COUNT16.COUNT.reg = (uint16_t)timer_period-4;
    while (TC3->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY); // wait for sync...
  } 
}

// Speed could be positive or negative
void setMotorM2Speed(float tspeed, int32_t dt)
{
  long timer_period;
  float accel;

  tspeed = constrain(tspeed,-max_speed_M2,max_speed_M2); // Limit max speed
  
  // We limit acceleration => speed ramp
  accel = (acceleration_M2 * float(dt)) / 1000.0; // We divide by 1000 because dt are in microseconds
  if ((tspeed - speed_M2) > accel) // We use long here to avoid overflow on the operation
    speed_M2 += accel;
  else if (((long)speed_M2 - tspeed) > accel)
    speed_M2 -= accel;
  else
    speed_M2 = tspeed;

  // Check if we need to change the direction pins
  if ((abs(speed_M2)<0.1) && (dir_M2 != 0))
    dir_M2 = 0;
  else if ((speed_M2 > 0) && (dir_M2 != 1)){
#ifdef INVERT_M2_AXIS
    REG_PORT_OUTCLR0 = PORT_PA06; // M2-DIR
#else
    REG_PORT_OUTSET0 = PORT_PA06;
#endif
    dir_M2 = 1;
  }
  else if ((speed_M2 < 0) && (dir_M2 != -1)){
#ifdef INVERT_M2_AXIS
    REG_PORT_OUTSET0 = PORT_PA06;  // M2-DIR 
#else
    REG_PORT_OUTCLR0 = PORT_PA06;
#endif
    dir_M2 = -1;
  }
  if (abs(speed_M2)< 1)
    timer_period = MINIMUN_TIMER_PERIOD;
  else if (speed_M2 > 0)
    timer_period = 46875 / speed_M2;//   3000000 / speed_M2; // 3Mhz timer (48Mhz / preescaler=16 = 3Mhz)
  else
    timer_period = 46875 / -speed_M2;//    3000000 / -speed_M2;
  if (timer_period > MINIMUN_TIMER_PERIOD)   // Check for minimun speed (maximun period without overflow)
    timer_period = MINIMUN_TIMER_PERIOD;

  // Change timer
  TC3->COUNT16.CC[0].reg = (uint16_t) timer_period;
  while (TC3->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY); // wait for sync...
 
  // Check  if we need to reset the timer...
  if (TC3->COUNT16.COUNT.reg > (uint16_t)timer_period){
    TC3->COUNT16.COUNT.reg = (uint16_t)timer_period-4;
    while (TC3->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY); // wait for sync...
  }
}


//// Speed could be positive or negative
//void setMotorXSpeed(float tspeed, long dt)
//{
//  long timer_period;
//  int16_t accel;
//
//  // Limit max speed
//  if (tspeed > max_speed_x)
//    tspeed = max_speed_x;
//  else if (tspeed < -max_speed_x)
//    tspeed = -max_speed_x;
//
//  // We limit acceleration => speed ramp
//  accel = (acceleration_x * float(dt)) / 1000.0; // We divide by 1000 because dt are in microseconds
//  if (((long)tspeed - speed_x) > accel) // We use long here to avoid overflow on the operation
//    speed_x += accel;
//  else if (((long)speed_x - tspeed) > accel)
//    speed_x -= accel;
//  else
//    speed_x = tspeed;
//
//  // Check if we need to change the direction pins
//  if ((speed_x == 0) && (dir_x != 0)){
//    dir_x = 0;
//    robot_stopped=true;
//  }
//  else if ((speed_x > 0) && (dir_x != 1)){
//    SET(PORTB, 4);
//    dir_x = 1;
//    robot_stopped=false;
//  }
//  else if ((speed_x < 0) && (dir_x != -1)){
//    CLR(PORTB, 4);
//    dir_x = -1;
//    robot_stopped=false;
//  }
//
//  if (speed_x == 0)
//    timer_period = MINIMUN_SPEED;
//  else if (speed_x > 0)
//    //timer_period = 2000000 / speed_x; // 2Mhz timer
//    //timer_period = 250000 / speed_x; // 250Khz timer
//    timer_period = 62500 / speed_x; // 62.5Khz timer
//  else
//    //timer_period = 2000000 / -speed_x;
//    //timer_period = 250000 / -speed_x;
//    timer_period = 62500 / -speed_x; // 62.5Khz timer
//
//  if (timer_period > MINIMUN_SPEED)   // Check for minimun speed (maximun period without overflow)
//    timer_period = MINIMUN_SPEED;
//
//  if (OCR1A != timer_period){
//    OCR1A = timer_period;
//    // Check  if we need to reset the timer...
//    if (TCNT1 > OCR1A)
//      TCNT1 = timer_period-2;
//  }
//}
//
//// Speed could be positive or negative
//void setMotorYSpeed(float tspeed, long dt)
//{
//  long timer_period;
//  float accel;
//
//  // Limit max speed
//  if (tspeed > max_speed_y)
//    tspeed = max_speed_y;
//  else if (tspeed < -max_speed_y)
//    tspeed = -max_speed_y;
//
//  // We limit acceleration => speed ramp
//  accel = (acceleration_y * float(dt)) / 1000.0; // We divide by 1000 because dt are in microseconds
//  if ((tspeed - speed_y) > accel)
//    speed_y += accel;
//  else if (((long)speed_y - tspeed) > accel)
//    speed_y -= accel;
//  else
//    speed_y = tspeed;
//
//  // Check if we need to change the direction pins
//  if ((abs(speed_y)<0.1) && (dir_y != 0)){
//    dir_y = 0;
//  }
//  else if ((speed_y > 0) && (dir_y != 1)){
//    SET(PORTC, 6);
//    dir_y = 1;
//  }
//  else if ((speed_y < 0) && (dir_y != -1)){
//    CLR(PORTC, 6);
//    dir_y = -1;
//  }
//
//  if (abs(speed_y)<1)
//    timer_period = MINIMUN_SPEED;
//  else if (speed_y > 0)
//    timer_period = timer1_clock / speed_y; // 250Khz timer
//  else
//    timer_period = timer1_clock / -speed_y;
//
//  if (timer_period > MINIMUN_SPEED){   // Check for minimun speed (maximun period without overflow)
//    //SerialUSB.println("!OVF");
//    timer_period = MINIMUN_SPEED;
//  }
//
//  OCR3A = timer_period;
//  // Check  if we need to reset the timer...
//  if (TCNT3 > OCR3A)
//    TCNT3 = timer_period-2;
//}


//Configures the TC to generate output events at the sample frequency.
//Configures the TC in Frequency Generation mode, with an event output once
//each time the audio sample frequency period expires.
void timersConfigure()
{
 // First we need to enable and configure the Generic Clock register 
 // Enable GCLK for TC4, TC5, TCC2 and TC3 (timer counter input clock) GCLK_CLKCTRL_ID(GCM_TC4_TC5)
 GCLK->CLKCTRL.reg = (uint16_t) (GCLK_CLKCTRL_CLKEN | GCLK_CLKCTRL_GEN_GCLK0 | GCLK_CLKCTRL_ID(GCM_TCC2_TC3));
 while (GCLK->STATUS.bit.SYNCBUSY);
 GCLK->CLKCTRL.reg = (uint16_t) (GCLK_CLKCTRL_CLKEN | GCLK_CLKCTRL_GEN_GCLK0 | GCLK_CLKCTRL_ID(GCM_TC4_TC5));
 while (GCLK->STATUS.bit.SYNCBUSY);
 
 // Configure Timer1
 TC3->COUNT16.CTRLA.reg = TC_CTRLA_SWRST;
 while (TC3->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY);
 while (TC3->COUNT16.CTRLA.bit.SWRST);

 // Set Timer counter Mode to 16 bits
 TC3->COUNT16.CTRLA.reg |= TC_CTRLA_MODE_COUNT16;
 // Set TC5 mode as match frequency
 TC3->COUNT16.CTRLA.reg |= TC_CTRLA_WAVEGEN_MFRQ;
 //set prescaler and enable TC5
 //TC3->COUNT16.CTRLA.reg |= TC_CTRLA_PRESCALER_DIV16 | TC_CTRLA_ENABLE;  // preescaler 16 48Mhz=>3Mhz
 //TC3->COUNT16.CTRLA.reg |= TC_CTRLA_PRESCALER_DIV256 | TC_CTRLA_ENABLE;  // preescaler 256 48Mhz=>187.5khz
 TC3->COUNT16.CTRLA.reg |= TC_CTRLA_PRESCALER_DIV1024 | TC_CTRLA_ENABLE;  // preescaler 1024 48Mhz=>46.875khz
 //set TC5 timer counter based off of the system clock and the user defined sample rate or waveform
 TC3->COUNT16.CC[0].reg = (uint16_t) MINIMUN_TIMER_PERIOD;
 
 while (TC3->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY);
 
 // Configure interrupt request
 NVIC_DisableIRQ(TC3_IRQn);
 NVIC_ClearPendingIRQ(TC3_IRQn);
 NVIC_SetPriority(TC3_IRQn, 0);
 NVIC_EnableIRQ(TC3_IRQn);

 // Enable interrupt request
 TC3->COUNT16.INTENSET.bit.MC0 = 1;
 while (TC3->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY); //wait until syncing

 // Configure Timer2 on TC5
 TC5->COUNT16.CTRLA.reg = TC_CTRLA_SWRST;
 while (TC5->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY);
 while (TC5->COUNT16.CTRLA.bit.SWRST);

 // Set Timer counter Mode to 16 bits
 TC5->COUNT16.CTRLA.reg |= TC_CTRLA_MODE_COUNT16;
 // Set TC5 mode as match frequency
 TC5->COUNT16.CTRLA.reg |= TC_CTRLA_WAVEGEN_MFRQ;
 //set prescaler and enable TC5
 //TC5->COUNT16.CTRLA.reg |= TC_CTRLA_PRESCALER_DIV16 | TC_CTRLA_ENABLE;  // preescaler 16 48Mhz=>3Mhz
 //TC5->COUNT16.CTRLA.reg |= TC_CTRLA_PRESCALER_DIV256 | TC_CTRLA_ENABLE;  // preescaler 256 48Mhz=>187.5khz
 TC5->COUNT16.CTRLA.reg |= TC_CTRLA_PRESCALER_DIV1024 | TC_CTRLA_ENABLE;  // preescaler 1024 48Mhz=>46.875khz
 //set TC5 timer counter based off of the system clock and the user defined sample rate or waveform
 TC5->COUNT16.CC[0].reg = (uint16_t) MINIMUN_TIMER_PERIOD;
 
 while (TC5->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY); // wait for sync...
 
 // Configure interrupt request
 NVIC_DisableIRQ(TC5_IRQn);
 NVIC_ClearPendingIRQ(TC5_IRQn);
 NVIC_SetPriority(TC5_IRQn, 0);
 NVIC_EnableIRQ(TC5_IRQn);

 // Enable interrupt request
 TC5->COUNT16.INTENSET.bit.MC0 = 1;
 while (TC5->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY); //wait until syncing

 // Configure Timer3 on TCC2
 //TCC2->CTRLA.reg = TC_CTRLA_SWRST;
 //while (TCCC2->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY);
 //while (TCCC2->COUNT16.CTRLA.bit.SWRST);
 //while (TCC2->SYNCBUSY.bit.ENABLE == 1); // wait for sync
 //while (TCC2->CTRLA.bit.SWRST);
 
 // Set Timer counter Mode to 16 bits
 //TCC2->CTRLA.reg |= TC_CTRLA_MODE_COUNT16;
 // Set TCC2 mode as match frequency
 //TCC2->CTRLA.reg |= TC_CTRLA_WAVEGEN_MFRQ;
 //TCC2->WAVE.reg |= TCC_WAVE_WAVEGEN_MFRQ;
 //set prescaler and enable TCC2
 //TCC2->CTRLA.reg |= TCC_CTRLA_PRESCALER_DIV16 | TCC_CTRLA_ENABLE;  // preescaler 16 48Mhz=>3Mhz
 //set TC5 timer counter based off of the system clock and the user defined sample rate or waveform
 //TCC2->CC[0].reg = (uint16_t)MINIMUN_TIMER_PERIOD;
 //TCC2->CTRLBCLR.reg |= TCC_CTRLBCLR_LUPD;   // Enable doble buffering
 
 //while (TCC2->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY); // wait for sync...
 //while (TCC2->SYNCBUSY.bit.ENABLE == 1); // wait for sync 
 
 // Configure interrupt request
 //NVIC_DisableIRQ(TCC2_IRQn);
 //NVIC_ClearPendingIRQ(TCC2_IRQn);
 //NVIC_SetPriority(TCC2_IRQn, 0);
 //NVIC_EnableIRQ(TCC2_IRQn);

 // Enable interrupt request
 //TCC2->COUNT16.INTENSET.bit.MC0 = 1;
 //TCC2->INTENSET.reg = 0;                 // disable all interrupts
 //TCC2->INTENSET.bit.OVF = 1;          // enable overfollow
 //TCC2->INTENSET.bit.MC0 = 1;          // enable compare match to CC0
 //while (TCC2->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY); //wait until syncing
 //while (TCC2->SYNCBUSY.bit.ENABLE == 1); // wait for sync 
} 

// This function enables Timers TC3 and TC5 and waits for it to be ready
void timersStart()
{
  TC3->COUNT16.CTRLA.reg |= TC_CTRLA_ENABLE; //set the CTRLA register
  while (TC3->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY); //wait until snyc'd
  TC5->COUNT16.CTRLA.reg |= TC_CTRLA_ENABLE; //set the CTRLA register
  while (TC5->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY); //wait until snyc'd
  //TCC2->CTRLA.reg |= TC_CTRLA_ENABLE; //set the CTRLA register
  //while (TCC2->STATUS.reg & TC_STATUS_SYNCBUSY); //wait until snyc'd
}

//Reset timers TC3 and TC5 
void timersReset()
{
  TC3->COUNT16.CTRLA.reg = TC_CTRLA_SWRST;
  while (TC3->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY);
  while (TC3->COUNT16.CTRLA.bit.SWRST);
  TC5->COUNT16.CTRLA.reg = TC_CTRLA_SWRST;
  while (TC5->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY);
  while (TC5->COUNT16.CTRLA.bit.SWRST);
}

// Disable timers TC3 and TC5
void timersDisable()
{
  TC3->COUNT16.CTRLA.reg &= ~TC_CTRLA_ENABLE;
  while (TC3->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY);
  TC5->COUNT16.CTRLA.reg &= ~TC_CTRLA_ENABLE;
  while (TC5->COUNT16.STATUS.reg & TC_STATUS_SYNCBUSY);
}



// Set Robot position in mm.
// This function check for valid robot positions values
void setPosition_mm(int target_x_mm_new)
{
  int target_x_mm;
  
  target_x_mm = target_x_mm_new;
  target_x_mm = constrain(target_x_mm, ROBOT_MIN_X, ROBOT_MAX_X);
  target_position_M1 = (float)target_x_mm * (X_AXIS_STEPS_PER_UNIT);
}

// Set Robot position in 1/10 mm.
// This function check for valid robot positions values
void setPosition_mm10(int target_x_mm10_new)
{
  int target_x_mm10;
  
  target_x_mm10 = target_x_mm10_new;
  target_x_mm10 = constrain(target_x_mm10, ROBOT_MIN_X*10, ROBOT_MAX_X*10);
  target_position_M1 = (float)target_x_mm10 * (X_AXIS_STEPS_PER_UNIT / 10.0);
}

// Set speed in steps/sec
void setSpeedS(float target_sx)
{
  target_sx = constrain(target_sx, 0, MAX_SPEED_M1);
  target_speed_M1 = target_sx;  
}
