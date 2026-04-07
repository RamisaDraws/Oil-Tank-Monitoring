#include <Adafruit_NeoPixel.h>
#include "pico/stdlib.h"
#include "Ultrasonic.h"
#include <ModbusSerial.h>
#include <EEPROM.h>

#define ULTRASONIC_PIN 27
#define BUTTON_PIN 0
#define SAVE_BUTTON_PIN 1
#define RGB_PIN 14
#define RGB_NUM 5

#define DEFAULT_TANK_HEIGHT 35
#define DEFAULT_TANK_DIA 19
#define DEFAULT_SLAVE_ID 13
int thresholds[RGB_NUM] = {90, 80, 70, 60, 50};


// EEPROM addresses
#define EEPROM_TANK_HEIGHT_ADDR 0
#define EEPROM_TANK_DIA_ADDR 1
//#define EEPROM_THRESHOLD_BASE 2  // 2, 3, 4, 5, 6
#define EEPROM_SLAVE_ID_ADDR 7

// Modbus register addresses
#define TANK_HEIGHT_HREG 200
#define TANK_DIA_HREG    201
#define SLAVE_ID_HREG    203
//#define THRESHOLD_START  202

#define DISTANCE_IREG    100
#define OIL_HEIGHT_IREG  101
#define OIL_VOL_IREG     102
#define OIL_PERCENT_IREG 103
#define SLAVE_ID_IREG  99
#define TANK_HEIGHT_IREG 104
#define TANK_DIA_IREG     105
//#define LED_BASE_IREG    105

volatile bool saveFlag = false;

Ultrasonic ultrasonic(ULTRASONIC_PIN);
Adafruit_NeoPixel pixel(RGB_NUM, RGB_PIN, NEO_GRB + NEO_KHZ800);
ModbusSerial mb;
volatile int currentSlaveId = DEFAULT_SLAVE_ID;

void setup() {
  //Serial.begin(9600);

  //set up button 
  io_bank0_hw->io[0].ctrl = IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0; //set up button pin to function as standard I/O pin
  sio_hw->gpio_oe_clr = (1 << 0); // Disable output, input mode
  pads_bank0_hw->io[0] &= ~PADS_BANK0_GPIO0_PDE_BITS; // Disable pull-down
  pads_bank0_hw->io[0] |= PADS_BANK0_GPIO0_PUE_BITS;  // Enable pull-up resistor. when button is not pressed, it reads High
  gpio_set_irq_enabled_with_callback(0, GPIO_IRQ_EDGE_FALL, true, &gpio_callback); //enable falling edge interrupt for GPIO 0

  // Set up SAVE button (GPIO 1)
  io_bank0_hw->io[SAVE_BUTTON_PIN].ctrl = IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0;
  sio_hw->gpio_oe_clr = (1 << SAVE_BUTTON_PIN); // Input mode
  pads_bank0_hw->io[SAVE_BUTTON_PIN] &= ~PADS_BANK0_GPIO0_PDE_BITS;
  pads_bank0_hw->io[SAVE_BUTTON_PIN] |= PADS_BANK0_GPIO0_PUE_BITS;
  gpio_set_irq_enabled(SAVE_BUTTON_PIN, GPIO_IRQ_EDGE_FALL, true);
    Serial2.setRX(21);
    Serial2.setTX(20);

    EEPROM.begin(64);
    // Check if EEPROM has been initialized before by checking a magic number
    const uint8_t MAGIC_NUMBER = 0xAA;
    const uint8_t MAGIC_NUMBER_ADDR = 63; // Use last byte for magic number
    
    if (EEPROM.read(MAGIC_NUMBER_ADDR) != MAGIC_NUMBER) {
        // First time run, initialize with defaults
        printf("Initializing EEPROM with defaults");
        EEPROM.write(EEPROM_TANK_HEIGHT_ADDR, DEFAULT_TANK_HEIGHT);
        EEPROM.write(EEPROM_TANK_DIA_ADDR, DEFAULT_TANK_DIA);
        EEPROM.write(EEPROM_SLAVE_ID_ADDR, DEFAULT_SLAVE_ID);
        
//        for (int i = 0; i < RGB_NUM; i++) {
//            EEPROM.write(EEPROM_THRESHOLD_BASE + i, 50 + i * 10);
//        }
        
        // Write magic number to indicate EEPROM is initialized
        EEPROM.write(MAGIC_NUMBER_ADDR, MAGIC_NUMBER);
        EEPROM.commit();
    }
    //printf("EEPROM initialized with defaults");

    
    

    
   

    // Load tank config from EEPROM
    
    int loadedHeight = EEPROM.read(EEPROM_TANK_HEIGHT_ADDR);
    int loadedDia = EEPROM.read(EEPROM_TANK_DIA_ADDR);
    int loadedSlaveId = EEPROM.read(EEPROM_SLAVE_ID_ADDR);
    printf("Loaded form EEPROM: Height: %d, Dia: %d, SlaveID: %d", loadedHeight, loadedDia, loadedSlaveId);

    mb.config(&Serial2, 9600, SERIAL_8N1);
    mb.setSlaveId(currentSlaveId);
    if (loadedSlaveId > 0 && loadedSlaveId <= 247) {
        currentSlaveId = loadedSlaveId;
    }
    mb.setSlaveId(currentSlaveId);
    mb.addHreg(SLAVE_ID_HREG, currentSlaveId);

    if (loadedHeight > 0)
        mb.addHreg(TANK_HEIGHT_HREG, loadedHeight);
    else
        mb.addHreg(TANK_HEIGHT_HREG, DEFAULT_TANK_HEIGHT);

    if (loadedDia > 0)
        mb.addHreg(TANK_DIA_HREG, loadedDia);
    else
        mb.addHreg(TANK_DIA_HREG, DEFAULT_TANK_DIA);

    // Load thresholds from EEPROM
//    for (int i = 0; i < RGB_NUM; i++) {
//        
//        int val = EEPROM.read(EEPROM_THRESHOLD_BASE +i);
//        if (val >= 0 && val <= 100)
//            mb.addHreg(THRESHOLD_START + i, val);
//        else
//            mb.addHreg(THRESHOLD_START + i, 50 + i * 10);
//    }

    // Input registers
    mb.addIreg(DISTANCE_IREG);
    mb.addIreg(OIL_HEIGHT_IREG);
    mb.addIreg(OIL_VOL_IREG);
    mb.addIreg(OIL_PERCENT_IREG);
    mb.addIreg(SLAVE_ID_IREG);
    mb.addIreg(TANK_HEIGHT_IREG);
    mb.addIreg(TANK_DIA_IREG);

    //the input registers for the lights
//    for (int i = 0; i < RGB_NUM; i++) {
//        mb.addIreg(LED_BASE_IREG + i);
//    }

    pixel.begin();
    pixel.clear();
    pixel.show();

    io_bank0_hw->io[ULTRASONIC_PIN].ctrl = IO_BANK0_GPIO0_CTRL_FUNCSEL_VALUE_SIO_0;
    sio_hw->gpio_oe_set = (1 << ULTRASONIC_PIN);

    //Serial.printf("Slave ID: %d\n", currentSlaveId);
}

void resetToDefaults() {
    // Reset values in EEPROM
    EEPROM.write(EEPROM_TANK_HEIGHT_ADDR, DEFAULT_TANK_HEIGHT);
    EEPROM.write(EEPROM_TANK_DIA_ADDR, DEFAULT_TANK_DIA);
    EEPROM.write(EEPROM_SLAVE_ID_ADDR, DEFAULT_SLAVE_ID);

//    for (int i = 0; i < RGB_NUM; i++) {
//        int defaultThresh = 50 + i * 10;
//        EEPROM.write(EEPROM_THRESHOLD_BASE + i, defaultThresh);
//        mb.Hreg(THRESHOLD_START + i, defaultThresh);
//    }

    EEPROM.commit();

    // Reset Modbus holding registers
    mb.Hreg(TANK_HEIGHT_HREG, DEFAULT_TANK_HEIGHT);
    mb.Hreg(TANK_DIA_HREG, DEFAULT_TANK_DIA);
    mb.Hreg(SLAVE_ID_HREG, DEFAULT_SLAVE_ID);
    //mb.setSlaveId(DEFAULT_SLAVE_ID);


}

void gpio_callback(uint gpio, uint32_t events) 
{
  if (gpio == 0 && (events & GPIO_IRQ_EDGE_FALL)) {
        resetToDefaults();
    }
    else if (gpio == SAVE_BUTTON_PIN && (events & GPIO_IRQ_EDGE_FALL)) {
        saveFlag = true;
    }
}

void updateRGB(int percentFull) {
    pixel.clear();
    for (int i = 0; i < RGB_NUM; i++) {
        //int threshold = mb.Hreg(THRESHOLD_START + i);
        if (percentFull >= thresholds[i]) {
            //mb.Ireg(LED_BASE_IREG + i, 1);
            //int colorIndex = RGB_NUM - 1 - i;
            switch (i) {
                case 4: pixel.setPixelColor(i, pixel.Color(0, 255, 0)); break;
                case 3: pixel.setPixelColor(i, pixel.Color(255, 255, 0)); break;
                case 2: pixel.setPixelColor(i, pixel.Color(255, 165, 0)); break;
                case 1: pixel.setPixelColor(i, pixel.Color(255, 100, 0)); break;
                case 0: pixel.setPixelColor(i, pixel.Color(255, 0, 0)); break;
            }
        } //else {
            //mb.Ireg(LED_BASE_IREG + i, 0);
        //}
    }
    pixel.show();
}



void loop() {
  

    mb.task();
    delay(10);

    if (saveFlag) {
      saveFlag = false;
  
      int height = mb.Hreg(TANK_HEIGHT_HREG);
      int dia = mb.Hreg(TANK_DIA_HREG);
      int slaveId = mb.Hreg(SLAVE_ID_HREG);
  
      if (height > 0)
          EEPROM.write(EEPROM_TANK_HEIGHT_ADDR, height);
      if (dia > 0)
          EEPROM.write(EEPROM_TANK_DIA_ADDR, dia);
      if (slaveId > 0 && slaveId <= 247)
          EEPROM.write(EEPROM_SLAVE_ID_ADDR, slaveId);
  
//      for (int i = 0; i < RGB_NUM; i++) {
//          int threshold = mb.Hreg(THRESHOLD_START + i);
//          if (threshold >= 0 && threshold <= 100)
//              EEPROM.write(EEPROM_THRESHOLD_BASE + i, threshold);
//      }
  
      EEPROM.commit();
  
      printf("Saved to EEPROM.");
    }

    int tankHeight = mb.Hreg(TANK_HEIGHT_HREG);
    int tankDia = mb.Hreg(TANK_DIA_HREG);
    int newSlaveId = mb.Hreg(SLAVE_ID_HREG);
    mb.Ireg(SLAVE_ID_IREG, currentSlaveId);


    mb.setSlaveId(newSlaveId);
    if (newSlaveId != currentSlaveId && newSlaveId > 0 && newSlaveId <= 247) {
        currentSlaveId = newSlaveId;
        mb.setSlaveId(currentSlaveId);
        printf("slave ID: %d\n", currentSlaveId);
           
        mb.Ireg(SLAVE_ID_IREG, currentSlaveId);
    }



    // Measure distance
    int distance = ultrasonic.MeasureInCentimeters();

    int radius = tankDia / 2;
    int oilHeight = tankHeight - distance;
    if (oilHeight < 0) oilHeight = 0;
    if (oilHeight > tankHeight) oilHeight = tankHeight;

    int volume = (3.1416 * radius * radius * oilHeight) / 1000;
    int percentFull = (oilHeight * radius* radius* 100) / (tankHeight*radius*radius);
    

    mb.Ireg(DISTANCE_IREG, distance);
    mb.Ireg(OIL_HEIGHT_IREG, oilHeight);
    mb.Ireg(OIL_VOL_IREG, volume);
    mb.Ireg(OIL_PERCENT_IREG, percentFull);
    mb.Ireg(TANK_HEIGHT_IREG, tankHeight);
    mb.Ireg(TANK_DIA_IREG, tankDia);
    mb.Ireg(SLAVE_ID_IREG, currentSlaveId);

    printf("slave ID: %d\n", currentSlaveId);
    printf("tank height: %d  tank dia: %d\n", tankHeight, tankDia);
    printf("percentage Full: %d\n", percentFull);
        

    updateRGB(percentFull);
    

    sleep_ms(100);
}
