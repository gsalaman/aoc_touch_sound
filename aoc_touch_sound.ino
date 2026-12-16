/*
 * aoc_touch_sound.ino
 *
 * Six QT1010 touch panels, each with its own sound on a YX5300 MP3 module.
 *   - Touching a panel starts its sound, looping.
 *   - Touching a different panel switches to that panel's sound.
 *   - Touching the panel whose sound is playing stops it.
 *   - A sound that has been playing for 5 minutes is stopped.
 * Only the current sound is tracked; there is no queue of earlier sounds.
 *
 * Target:  ATtiny84 using ATTinyCore (Tools > Board > ATtinyCore >
 *          ATtiny24/44/84(a) (No bootloader), Chip: ATtiny84,
 *          Clock: 8 MHz (internal), Pin Mapping: Clockwise).
 *          Run "Burn Bootloader" once to set the 8 MHz fuse.
 *
 * Wiring:
 * * UPDATE ME
 *   PA0..PA3  QT1010 OUT pins for panels A..D (active HIGH while touched).
 *   PA7       QT1010 OUT pin for panel E.
 *   PB2       QT1010 OUT pin for panel F.
 *   PB0       Serial TX  -> YX5300 RX
 *   PB1       Serial RX  <- YX5300 TX (optional; not used by this sketch)
 *   PA4..PA6  Left free: these are the ISP programming pins (SCK, MISO, MOSI).
 *
 * SD card: put the sounds in folder 01 on the card, named 001xxx.mp3
 * (panel A) through 006xxx.mp3 (panel F).
 */

#include <SoftwareSerial.h>

#define NUM_PANELS 6

#define DEBUG_PIN 6


const uint8_t TOUCH_PINS[NUM_PANELS] = { 0, 1, 2, 3, 4, 5 };

#define VOLUME_PIN A7

const uint8_t YX_RX_PIN = 10;   
const uint8_t YX_TX_PIN = 9;  // unused

/* YX5300 command codes */
const uint8_t YX_CMD_PLAY_FOLDER_FILE = 0x0F;
const uint8_t YX_CMD_SINGLE_CYCLE     = 0x19;
const uint8_t YX_CMD_SELECT_DEVICE    = 0x09;
const uint8_t YX_CMD_STOP             = 0x16;
const uint8_t YX_DEVICE_TF_CARD       = 0x02;
const uint8_t YX_SOUND_FOLDER         = 0x01;
const uint8_t YX_CMD_SET_VOLUME       = 0x06;

const uint8_t NO_SOUND = 0xFF;   /* value of currentSound when nothing is playing */

const unsigned long MAX_PLAY_MS      = 5UL * 60UL * 1000UL;   /* 5 minutes */
const unsigned long LOOP_DELAY_MS    = 20;    /* also serves as the debounce time */
const unsigned long YX_BOOT_DELAY_MS = 500;

SoftwareSerial yxSerial(YX_RX_PIN, YX_TX_PIN);

uint8_t       currentSound   = NO_SOUND;   /* panel whose sound is playing */
unsigned long playStartMs    = 0;          /* millis() when that sound started */
uint8_t       prevTouchMask  = 0;


/*
 * yxSendCommand
 *
 * Sends one 8-byte command frame to the YX5300:
 *   7E FF 06 <cmd> 00 <dataHigh> <dataLow> EF
 *
 * cmd       - YX5300 command code
 * dataHigh  - high byte of the command argument
 * dataLow   - low byte of the command argument
 */
void yxSendCommand(uint8_t cmd, uint8_t dataHigh, uint8_t dataLow)
{
  const uint8_t frame[8] = { 0x7E, 0xFF, 0x06, cmd, 0x00, dataHigh, dataLow, 0xEF };

  yxSerial.write(frame, sizeof(frame));
  delay(20);   /* give the module time to process the command */
}


/*
 * playSoundLooped
 *
 * Starts the given panel's sound, sets the YX5300 to repeat it, and
 * records it as the current sound along with its start time.
 *
 * panel  - panel index 0..NUM_PANELS-1 (plays file number panel + 1)
 */
void playSoundLooped(uint8_t panel)
{
  yxSendCommand(YX_CMD_PLAY_FOLDER_FILE, YX_SOUND_FOLDER, panel + 1);
  yxSendCommand(YX_CMD_SINGLE_CYCLE, 0x00, 0x00);   /* 0x00 = repeat current track */

  currentSound = panel;
  playStartMs  = millis();

  //digitalWrite(DEBUG_PIN, HIGH);
}


/*
 * stopSound
 *
 * Stops playback on the YX5300 and records that nothing is playing.
 */
void stopSound()
{
  yxSendCommand(YX_CMD_STOP, 0x00, 0x00);

  currentSound = NO_SOUND;

  //digitalWrite(DEBUG_PIN, LOW);
}


/*
 * readTouches
 *
 * Reads all QT1010 outputs.
 *
 * Returns a bit mask with bit n set when panel n is being touched.
 */
uint8_t readTouches()
{
  uint8_t mask = 0;
  uint8_t panel;

  for (panel = 0; panel < NUM_PANELS; panel++)
  {
    if (digitalRead(TOUCH_PINS[panel]) == HIGH)
    {
      mask |= (1 << panel);
    }
  }
  return mask;
}


/*
 * handlePanelTouched
 *
 * Stops the sound if this panel's sound is the one playing; otherwise
 * starts this panel's sound, replacing whatever was playing.
 *
 * panel  - index of the panel that was just touched
 */
void handlePanelTouched(uint8_t panel)
{
  if (currentSound == panel)
  {
    stopSound();
  }
  else
  {
    playSoundLooped(panel);
  }
}


/*
 * checkPlayTimeout
 *
 * Stops the current sound once it has been playing for MAX_PLAY_MS.
 * The subtraction stays correct when millis() wraps around (~49 days).
 */
void checkPlayTimeout()
{
  if ((currentSound != NO_SOUND) && (millis() - playStartMs >= MAX_PLAY_MS))
  {
    stopSound();
  }
}

uint8_t last_vol = 0;
void checkVolume()
{
  uint8_t current_vol;
  uint16_t analog_volume;
  
  analog_volume = analogRead(VOLUME_PIN);
  current_vol = map(analog_volume, 0, 1023, 0, 30);
  if (current_vol != last_vol)
  {
    yxSendCommand(YX_CMD_SET_VOLUME, 0x00, current_vol);
    last_vol = current_vol;
  }
}

/*
 * setup
 *
 * Configures the pins, starts the serial link and gets the YX5300 ready,
 * reading from the SD card with nothing playing.
 */
void setup()
{
  uint8_t panel;
  uint8_t i;
  
  for (panel = 0; panel < NUM_PANELS; panel++)
  {
    pinMode(TOUCH_PINS[panel], INPUT);
  }
  
  //pinMode(DEBUG_PIN, OUTPUT);

  yxSerial.begin(9600);
  delay(YX_BOOT_DELAY_MS);   /* let the YX5300 power up */

  yxSendCommand(YX_CMD_SELECT_DEVICE, 0x00, YX_DEVICE_TF_CARD);
  delay(200);
  stopSound();

  prevTouchMask = readTouches();

  // power up boot test for debug LED
#if 0
for (i=0; i<5; i++)
  {
    delay(1000);
    digitalWrite(DEBUG_PIN, HIGH);
    delay(1000);
    digitalWrite(DEBUG_PIN, LOW);
  }
  
  //and then, for kicks and giggles, lets start a sound!
#endif

  for(i=0; i<6; i++)
  {
    handlePanelTouched(i);
    delay(2000);
    stopSound();
  }

}


/*
 * loop
 *
 * Polls the touch panels, reacting to each new touch (rising edge), and
 * stops a sound that has played too long.
 */
void loop()
{
  uint8_t touchMask   = readTouches();
  uint8_t pressedMask = touchMask & ~prevTouchMask;
  uint8_t panel;

  for (panel = 0; panel < NUM_PANELS; panel++)
  {
    if (pressedMask & (1 << panel))
    {
      handlePanelTouched(panel);
    }
  }

  checkPlayTimeout();

  prevTouchMask = touchMask;

  checkVolume();
  
  delay(LOOP_DELAY_MS);
}
