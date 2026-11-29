// Camera Slider (JJrobots) - BLE (HM-10) version
#include <stdint.h>

// This depends on the pulley teeth and microstepping. For 20 teeth GT2 and 1/16 => 80  200*16 = 3200/(20*2mm) = 80
#define X_AXIS_STEPS_PER_UNIT 43.5
//Convert steps to degrees: 200 steps *16 (microstepping) * (motor reduction) / 360 degrees = 8.888
// Calibration: X_AXIS_STEPS_PER_UNIT is the original JJrobots value. Verify it on your rail:
// start with RAIL LENGTH = 100 mm and measure the real travel. new = 43.5 * 100 / measured_mm
#define Y_MOTOR_REDUCTION 5 // 80/16 (80 teeth printed pulley, 16 teeth motor pulley)
#define Y_AXIS_STEPS_PER_UNIT (200.0*16.0*Y_MOTOR_REDUCTION/360.0)   // steps per degree (=44.44 for 5:1)

#define MAX_ACCEL_M1 2  
#define MAX_ACCEL_M2 2

#define MIN_SPEED_M1 1
#define MAX_SPEED_M1 2500   // Maximun speed in steps/seg (max 32000)
#define MAX_SPEED_M2 4000   // Maximun speed in steps/seg (max 32000)

#define MAX_Y_MOTOR_CONTROL_P 15.0 //12.0 // P control of motor2 absolute angle

// Robot min and max in mm
#define ROBOT_MIN_X 0
#define ROBOT_MAX_X 600  // Max usable travel in mm (600 mm rail). Hard limit for RAIL LENGTH from the app
#define ROBOT_MIN_RAIL 10 // Minimum RAIL LENGTH accepted from the app (mm)
#define ROBOT_INITIAL_POSITION_X 0  // Initial robot position in mm. The robot must be set at this position at start time (steps initialization)

// Utils
#define CLR(x,y) (x&=(~(1<<y)))
#define SET(x,y) (x|=(1<<y))

#define RAD2GRAD 57.2957795
#define GRAD2RAD 0.01745329251994329576923690768489

#define MINIMUN_SPEED 62500 // Fo timer counter 

// Wi-Fi (ESP8266) control. 1 = on (original behaviour, works with the original app over the SLIDERxx network)
// 0 = off: the ESP8266 is not configured at start-up and its serial port is ignored. Use 0 when you control
// the slider only over Bluetooth, or when the board has no ESP8266 with AT firmware (otherwise start-up waits
// about 40 s for the missing module to answer).
#define WIFI_ENABLED 1

#define TELEMETRY "192.168.4.2"

#define MSGMAXLEN 20  // Max message length. Message from the APP (parameters)

#define ENDWAIT 20   // Rail end wait (in main loop steps, 100=0.5sec)

#define DELAYED_START_SECONDS 15 // Countdown for delayed start / continue (J3CS, J4CS)

// Bluetooth (HM-10 / AT-09 BLE module) on SERCOM2, using the free SERVO pins of the DEVIA board
// HM-10 TXD -> D3 (SERVO1, PA09, SERCOM2 PAD1 = RX)
// HM-10 RXD -> D4 (SERVO2, PA08, SERCOM2 PAD0 = TX)
#define BLE_RX_PIN 3
#define BLE_TX_PIN 4
#define BLE_BAUD 9600        // HM-10 factory default
#define STATUS_PERIOD_MOVING 200   // ms between status lines while moving / counting down
#define STATUS_PERIOD_IDLE 1000    // ms between status lines when stopped

#define MINIMUN_TIMER_PERIOD 62500 //32000 // For timer counters 

#define GREEN_LED A1
#define RED_LED A2
#define SWITCH_IN 30


// Message variables
uint8_t newMessage;
uint8_t MsgBuffer[MSGMAXLEN];
int32_t SliderSize=600;
int32_t ObjectDistance=500;
int32_t ObjectPosition=300;
float CameraSpeed=25;
uint8_t CameraSliderState=0;
uint8_t oldCameraSliderState=0;
int8_t CameraSliderDirection=-1;
boolean move_motor;
uint8_t speedUpdate=0;          // J5CS received: apply new speed
bool countdown_active=false;    // Delayed start/continue in progress
uint8_t countdown_target=0;     // 1=start from init, 2=continue
unsigned long countdown_end=0;  // millis() when the countdown ends

// Timer variables
long timer_value;
long timer_old1;
long timer_old2;
long dt1;
long dt2;
long dt2_period;
long loop_counter;
int end_wait_counter=0;

String MAC;

// kinematic variables
// position, speed and acceleration are in step units
volatile int32_t position_M1;  // This variables are modified inside the Timer interrupts
volatile int32_t position_M2;  // This variables are modified inside the Timer interrupts

int32_t position_x_old;
int32_t timer1_clock = 62500;

float speed_M1;
float speed_M2;
float target_speed_M2;
int32_t max_speed_M1;
int32_t max_speed_M2;
bool robot_stopped=true;

int8_t dir_M1;     //(dir=1 positive, dir=-1 negative)
int8_t dir_M2;     //(dir=1 positive, dir=-1 negative)
int32_t target_position_M1;
float target_speed_M1;
float acceleration_M1 = MAX_ACCEL_M1;
float acceleration_M2 = MAX_ACCEL_M2;

float target_angle_M2=0.0;
float target_angle_M2_old=0.0;

int32_t pos_stop_M1;
//uint16_t com_pos_x;

int16_t myAbs(int16_t param)
{
  if (param<0)
    return -param;
  else
    return param;
}

long myAbsLong(long param)
{
  if (param<0)
    return -param;
  else
    return param;
}

int sign(float val)
{
  if (val<0)
    return(-1);
  else
    return(1);
}
