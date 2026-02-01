

#ifdef __G031FXP__
    #define LED_BUILTIN PA4
    #define PWM_INPUT_PIN PA6   // Timer3 CH1
    #define PWM_OUTPUT_PIN PA0  // Timer2 CH1
    #define TIMER_PRESCALER 64  // 64MHZ STM32 clock div 64 --> timer clock 1MHz
    HardwareSerial Serial1(PB7_ALT0,PB6_ALT0);
    
    #define NR_OFF_PWM_OUT 4
    uint32_t PWM_Tim_Pin_Map[NR_OFF_PWM_OUT] = {PA0,PA1,PA2,PA3};
#endif

#ifdef __BLUEPILL__
    
    #include <Wire.h>
    #include <Adafruit_GFX.h>
    #include <Adafruit_SSD1306.h>


    #define SCL1 42 // PB6 SCL1
    #define SDA1 43 // PB7 SDA1
//    #define SCL1 45 // PB8 SCL1
//    #define SDA1 46 // PB9 SDA1
    #define SCL2 21 // PB11 SCL2
    #define SDA2 22 // PB10 SDA2


    #define LED_BUILTIN PB2
    #define PWM_INPUT_PIN PA8   // Tim1 CH1
    #define TIMER_PRESCALER 48  // 72MHZ STM32 clock div 72 --> timer clock 1MHz

    HardwareSerial Serial1(PA10,PA9);                   //USART1
    static HardwareSerial CrsfSerialStream(PA3,PA2);    //USART2

    #define NR_OF_PWM_OUT 8

    uint32_t PWM_Tim_Pin_Map[NR_OF_PWM_OUT] = {PA0,PA1,PB10,PB11,PA6,PA7_ALT1,PB0_ALT1,PB1_ALT1};
    
 //   TwoWire Wire2(2,I2C_FAST_MODE);
    TwoWire Wire2(2);

    #define WIRE Wire
    #define WIRE2 Wire2
    Adafruit_SSD1306 display = Adafruit_SSD1306(128, 64);

#endif