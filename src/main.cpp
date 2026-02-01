#include <Arduino.h>
#include <target.h>

//#define __DEBUG

#define __PRINT_MEASUREMENTS__

#define SerialDebug Serial
//#define SerialDebug Serial1


/*
  HW Timer code taken from here 
  https://github.com/stm32duino/Arduino_Core_STM32/wiki/HardwareTimer-library
  https://github.com/stm32duino/STM32Examples/blob/main/examples/Peripherals/HardwareTimer/Frequency_Dutycycle_measurement/Frequency_Dutycycle_measurement.ino

  Frequency and dutycycle measurement
  This example shows how to configure HardwareTimer to measure external signal frequency and dutycycle.
  The input PWM_INPUT_PIN will be connected to 2 channel of the timer, one for rising edge the other for falling edge.
  Each time a rising edge is detected on the input pin, hardware will save counter value into one of the CaptureCompare register.
  Each time a falling edge is detected on the input pin, hardware will save counter value into the other CaptureCompare register.
  External signal (signal generator for example) should be connected to `D2`.

  Changes to the code by Felix 17.2.25: 
  volatile uint32_t changed to volatile uint16_t to be in line with the 16 bit timer registers and use wrap around properties of subtraction.
  No more if < or >= case distinction required.
  removed if else case distinction -> just simple subtraction, as long as rollover compare count is <=1 all is good else set the values to zero or max_value
*/

int simpleI2cScan();
void cycle_SERVO_PWM_out(uint32_t channel);

void setup_I2C_display(void){
#ifdef __BLUEPILL__

  delay(100);
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C); // Address 0x3C for 128x32
  display.display();
  delay(1000);
  display.clearDisplay();
  display.display();
#endif
}


/* 
  HARDWARE TIMER PWM section
  Note: Please verify that for your board,'PWM_INPUT_PIN' used for PWM has HardwareTimer capability
  This is specially true for F1 serie (BluePill, ...)
*/

#if !defined(STM32_CORE_VERSION) || (STM32_CORE_VERSION  < 0x01090000)
#error "Due to API change, this sketch is compatible with STM32_CORE_VERSION  >= 0x01090000"
#endif


uint32_t channelRising, channelFalling;
uint32_t Tim_out_channel[NR_OF_PWM_OUT];


uint8_t i=0;

HardwareTimer *My_PWM_In_Tim;
//HardwareTimer *My_PWM_Out1_Tim;
//HardwareTimer *My_PWM_Out2_Tim;
HardwareTimer *My_PWM_Out_Tim[NR_OF_PWM_OUT];


volatile uint32_t out_PWM_value;
volatile uint32_t FrequencyMeasuredX1000;
volatile uint32_t FrequencyMeasuredX100;
volatile uint16_t FrequencyMeasured, DutycycleMeasured, PeriodMeasured, LastPeriodCapture = 0, CurrentCapture, HighStateMeasured;
uint32_t input_freq = 0; 
volatile uint32_t rolloverCompareCount = 0;

char  iFormatedString[30];

/* // Rollover int call back is not required, as the out_PWM_value can be changed at any time no need to sync
void Rollover_out_callback(void){
  My_PWM_Out_Tim->setCaptureCompare(Tim_out1_channel[0], out_PWM_value, TICK_COMPARE_FORMAT);
}
*/

/**
    @brief  Input capture interrupt callback : Compute frequency and dutycycle of input signal

*/
void TIMINPUT_Capture_Rising_IT_callback(void)
{
  CurrentCapture = My_PWM_In_Tim->getCaptureCompare(channelRising);
  /* frequency computation */
  PeriodMeasured = (CurrentCapture - LastPeriodCapture);
  FrequencyMeasuredX1000 = (input_freq*1000) / PeriodMeasured;
  DutycycleMeasured = (HighStateMeasured * 1000) / PeriodMeasured;
  LastPeriodCapture = CurrentCapture;
  rolloverCompareCount = 0;
}

/* In case of timer rollover, frequency is to low to be measured set values to 0
   To reduce minimum frequency, it is possible to increase prescaler. But this is at a cost of precision. */
void Rollover_IT_callback(void)
{
  rolloverCompareCount++;
  if (rolloverCompareCount > 1)
  {
    FrequencyMeasuredX1000 = 0;
    DutycycleMeasured = 0;
    PeriodMeasured = 0xffff;
    HighStateMeasured = 0;
  }
}

/**
    @brief  Input capture interrupt callback : Compute frequency and dutycycle of input signal

*/
void TIMINPUT_Capture_Falling_IT_callback(void)
{
  /* prepare DutyCycle computation */
  CurrentCapture = My_PWM_In_Tim->getCaptureCompare(channelFalling);
  HighStateMeasured = CurrentCapture - LastPeriodCapture;
}

//void setup_PWM()

void setup_HW_OUT_PWM(void)
{
  // no need to configure pin, it will be done by HardwareTimer configuration

  uint32_t PrescalerFactor = TIMER_PRESCALER;

  // Automatically retrieve TIM instance and channel associated to pin
  // This is used to be compatible with all STM32 series automatically.
  for (int i=0; i<NR_OF_PWM_OUT;i++){
    TIM_TypeDef *Instance = (TIM_TypeDef *)pinmap_peripheral(digitalPinToPinName(PWM_Tim_Pin_Map[i]), PinMap_PWM);
    //SerialDebug.println(digitalPinToPinName(PWM_Tim_Pin_Map[i]));
    //Instantiate HardwareTimer object. Thanks to 'new' instantiation, HardwareTimer is not destructed when setup() function is finished.
    My_PWM_Out_Tim[i] = new HardwareTimer(Instance);
    sprintf(iFormatedString," %08X", (void *)My_PWM_Out_Tim[i]);
    SerialDebug.println(iFormatedString);
 
    My_PWM_Out_Tim[i]->setPrescaleFactor(PrescalerFactor);
    My_PWM_Out_Tim[i]->setOverflow(20000,TICK_FORMAT);   //50Hz;
    SerialDebug.println("timer group 1 init");
  
    Tim_out_channel[i] = STM_PIN_CHANNEL(pinmap_function(digitalPinToPinName(PWM_Tim_Pin_Map[i]), PinMap_PWM));
    sprintf(iFormatedString,"i = %02d, Tim_Out_Channel = %02d, Pin_Map= %04X", i, Tim_out_channel[i],PWM_Tim_Pin_Map[i]);
    SerialDebug.println(iFormatedString);
    My_PWM_Out_Tim[i]->setMode(Tim_out_channel[i], TIMER_OUTPUT_COMPARE_PWM1, PWM_Tim_Pin_Map[i]);
    My_PWM_Out_Tim[i]->setCaptureCompare(Tim_out_channel[i], (uint32_t) (1500+i*100), TICK_COMPARE_FORMAT);
  
    My_PWM_Out_Tim[i]->resume();
    sprintf(iFormatedString,"timer channel %d started",i);
    SerialDebug.println(iFormatedString);
  }
}

void setup_HW_IN_PWM(void)
{
  // Automatically retrieve TIM instance and channelRising associated to PWM_INPUT_PIN
  // This is used to be compatible with all STM32 series automatically.
  TIM_TypeDef *Instance = (TIM_TypeDef *)pinmap_peripheral(digitalPinToPinName(PWM_INPUT_PIN), PinMap_PWM);
  channelRising = STM_PIN_CHANNEL(pinmap_function(digitalPinToPinName(PWM_INPUT_PIN), PinMap_PWM));

  // channelRisings come by pair for TIMER_INPUT_FREQ_DUTY_MEASUREMENT mode:
  // channelRising1 is associated to channelFalling and channelRising3 is associated with channelRising4
  switch (channelRising) {
    case 1:
      channelFalling = 2;
      break;
    case 2:
      channelFalling = 1;
      break;
    case 3:
      channelFalling = 4;
      break;
    case 4:
      channelFalling = 3;
      break;
  }

  // Instantiate HardwareTimer object. Thanks to 'new' instantiation, HardwareTimer is not destructed when setup() function is finished.
  My_PWM_In_Tim = new HardwareTimer(Instance);
  SerialDebug.println("channel_R = "+String(channelRising)+", channel_F = "+String(channelFalling));

  // Configure rising edge detection to measure frequency
  My_PWM_In_Tim->setMode(channelRising, TIMER_INPUT_FREQ_DUTY_MEASUREMENT, PWM_INPUT_PIN);

  // With a PrescalerFactor = 1, the minimum frequency value to measure is : TIM counter clock / CCR MAX
  //  = (SystemCoreClock) / 65535
  // Example on Nucleo_L476RG with systemClock at 80MHz, the minimum frequency is around 1,2 khz
  // To reduce minimum frequency, it is possible to increase prescaler. But this is at a cost of precision.
  // The maximum frequency depends on processing of both interruptions and thus depend on board used
  // Example on Nucleo_L476RG with systemClock at 80MHz the interruptions processing is around 10 microseconds and thus Max frequency is around 100kHz
  uint32_t PrescalerFactor = TIMER_PRESCALER;
  My_PWM_In_Tim->setPrescaleFactor(PrescalerFactor);
  My_PWM_In_Tim->setOverflow(0x10000); // Max Period value to have the largest possible time to detect rising edge and avoid timer rollover
  My_PWM_In_Tim->attachInterrupt(channelRising, TIMINPUT_Capture_Rising_IT_callback);
  My_PWM_In_Tim->attachInterrupt(channelFalling, TIMINPUT_Capture_Falling_IT_callback);
  // Start the captue timer for PWM input measurement
  My_PWM_In_Tim->resume();
}

// Display section

#include "I2C_SCANNER.h"

I2C_SCANNER scanner;


void setup_i2C_scanner()
{

  SerialDebug.println();
  SerialDebug.println(__FILE__);
  SerialDebug.print("I2C_SCANNER_LIB_VERSION: ");
  SerialDebug.println(I2C_SCANNER_LIB_VERSION);
  SerialDebug.println();

//  Wire.begin();
  scanner.begin();

  int ports = scanner.getWirePortCount();
  SerialDebug.print("PORTS: \t");
  SerialDebug.println(ports);

  for (int port = 0; port < ports; port++)
  {
    scanner.setWire(port);
    int fnd = simpleI2cScan();
    SerialDebug.print("found: \t");
    SerialDebug.println(fnd);
  }

  SerialDebug.println("\ndone...");
}



void setup()
{
  SerialDebug.begin(115200);
#ifdef __DEBUG  
  while (!SerialDebug);
#endif


  pinMode(LED_BUILTIN, OUTPUT);
  delay(100);

#ifndef __G031FXP__
  Wire.begin(SDA1, SCL1);
  Wire2.begin(SDA2, SCL2);
  setup_I2C_display();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(2);
  display.clearDisplay();
  display.display();
  setup_i2C_scanner();
#endif

  setup_HW_OUT_PWM();
  setup_HW_IN_PWM();

SerialDebug.println("Setup end");
  // Compute this scale factor only once
  input_freq = My_PWM_In_Tim->getTimerClkFreq() / My_PWM_In_Tim->getPrescaleFactor();
}

uint32_t microseconds=0;

void loop()
{

  if ((micros()- microseconds) >= 714197){

    microseconds = micros();  
    FrequencyMeasured = (FrequencyMeasuredX1000 + 5) / 1000;
    FrequencyMeasuredX100=(((FrequencyMeasuredX1000+5)/10)%100);
#ifdef __PRINT_MEASUREMENTS__    
    sprintf(iFormatedString,"Frequency = %3d.%02d Hz, ",FrequencyMeasured,FrequencyMeasuredX100);
    SerialDebug.printf(iFormatedString);
    sprintf(iFormatedString,"Period =%6dms, ", PeriodMeasured);
    SerialDebug.printf(iFormatedString);
    sprintf(iFormatedString,"Dutycycle =  %3dpM, ", DutycycleMeasured);
    SerialDebug.printf(iFormatedString);
    sprintf(iFormatedString,"Pulselength =%5dus, ", HighStateMeasured);
    SerialDebug.printf(iFormatedString);    
    SerialDebug.print((String)"Timerfrequency = " + input_freq + "Hz");
    SerialDebug.println();
#endif    
    digitalWrite(LED_BUILTIN,(i&0x1));

#ifndef __G031FXP__
    display.clearDisplay();
    sprintf(iFormatedString, "Servo %04d", HighStateMeasured );
    display.setCursor(0,0);
    display.print(iFormatedString);
    sprintf(iFormatedString, "Rate %3d.%01d", FrequencyMeasured,((FrequencyMeasuredX1000+50)/100)%10);
    display.setCursor(0,20);
    display.print(iFormatedString);
  display.display();
#endif
  cycle_SERVO_PWM_out (0);
  }
}


void cycle_SERVO_PWM_out(uint32_t channel)
{
  uint32_t outPWM_value;
  i++;
  i%=40;
  if (i<20)   out_PWM_value = (i-10)*65 +1500;
  else out_PWM_value = (-i+30)*65 +1500;
  My_PWM_Out_Tim[channel]->setCaptureCompare(Tim_out_channel[channel], out_PWM_value, TICK_COMPARE_FORMAT);  
}

int simpleI2cScan()
{
  int count = 0;
  for (int addr = 0; addr < 128; addr++)
  {
    if (addr % 8 == 0) SerialDebug.println();
    if (scanner.ping(addr))
    {
      SerialDebug.print("0x");
      SerialDebug.print(addr,HEX);
      count++;
    }
    else
    {
      SerialDebug.print("-");
    }
    SerialDebug.print("\t");
  }
  SerialDebug.println();
  SerialDebug.println();
  return count;
}
