/***************************************************
  Adafruit invests time and resources providing this open source code,
  please support Adafruit and open-source hardware by purchasing
  products from Adafruit!

  Written by Limor Fried/Ladyada for Adafruit Industries.
  MIT license, all text above must be included in any redistribution
 ****************************************************/

#include "Adafruit_ThinkInk.h"
#include "RTClib.h"
#include "Adafruit_LEDBackpack.h"

#ifdef ARDUINO_ADAFRUIT_FEATHER_RP2040_THINKINK  // detects if compiling for \
                                                 // Feather RP2040 ThinkInk
#define EPD_DC PIN_EPD_DC                        // ThinkInk 24-pin connector DC
#define EPD_CS PIN_EPD_CS                        // ThinkInk 24-pin connector CS
#define EPD_BUSY PIN_EPD_BUSY                    // ThinkInk 24-pin connector Busy
#define SRAM_CS -1                               // use onboard RAM
#define EPD_RESET PIN_EPD_RESET                  // ThinkInk 24-pin connector Reset
#define EPD_SPI &SPI1                            // secondary SPI for ThinkInk
#else
#define EPD_DC 10
#define EPD_CS 9
#define EPD_BUSY 7  // can set to -1 to not use a pin (will wait a fixed delay)
#define SRAM_CS 6
#define EPD_RESET 8   // can set to -1 and share with microcontroller Reset!
#define EPD_SPI &SPI  // primary SPI
#endif

#define TIME_24_HOUR true

#define NUM_CHARS_IN_QUOTE_LINE (48)

ThinkInk_290_Mono_M06 eink(EPD_DC, EPD_RESET, EPD_CS, SRAM_CS, EPD_BUSY, EPD_SPI);
RTC_DS3231 rtc;
Adafruit_7segment clockDisplay = Adafruit_7segment();

int hours = 0;
int minutes = 0;
int seconds = 0;
bool colonState = true;

DateTime prev_datetime;
bool has_prev_datetime = false;


unsigned int brightness = 0;
const char daysOfTheWeek[7][12] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
const unsigned int cumm_start_days_in_month_normal_year[12] = {0,31,59,90,120,151,181,212,243,273,304,334};
const unsigned int cumm_start_days_in_month_leap_year[12] = {0,31,60,91,121,152,182,213,244,274,305,335};


const char* quotes[] = {
  "You can go to hell without moving an inch, just focus on what you lack. You can taste heaven without leaving earth, just rejoice in what you have.",
  "I'd rather have a bottle in front of me than a frontal lobotomy  --Ben",
  "Be excellent to each other. And, party on dudes. --Bill and Ted", 
  "An eye for an eye will leave the whole world blind.  --Gandhi"};
const size_t kNumQuotes = sizeof(quotes) / sizeof(&quotes[0]);

unsigned int GetDayInYear(const DateTime& date_time) {
  if (!date_time.isValid()) {
    return 0;
  }

  if (date_time.year() % 4 == 0) {
    return cumm_start_days_in_month_leap_year[date_time.month() - 1] + date_time.day();
  }
  return cumm_start_days_in_month_normal_year[date_time.month() - 1] + date_time.day();
}

// Go through the characters until the last space in a line is found, then instead of a space
// insert a line ending. 
int FormatInLines(const char* str, char* buf, size_t buf_size, size_t num_chars_in_line) {
  // Look for the last space that does not exceed num_chars_in_line
  size_t last_space_pos = 0;
  size_t pos = 0;
  size_t line_begin = 0;

  if (buf_size == 0) {
    return -1;
  }

  while (true) {
    if (pos >= buf_size) {
      buf[pos-1] = 0;
      return -2;
    }

    buf[pos] = str[pos];
    
    if (str[pos] == 0) {
      return 0;
    }

    if (str[pos] == ' ') {
      last_space_pos = pos;
    }

    const size_t pos_in_line = pos - line_begin;
    if (pos_in_line > num_chars_in_line) {
      // corner case, no space 
      if (pos - last_space_pos < num_chars_in_line) {
        buf[last_space_pos] = '\n';
        line_begin = last_space_pos + 1;
      }
    }

    ++pos;
  }

  return -3;

}

void setup() {
  Serial.begin(115200);
  while (!Serial) {
    delay(10);
  }

  eink.begin();
  rtc.begin();
  clockDisplay.begin();

  has_prev_datetime = false;
}

void loop() {
  const DateTime now = rtc.now();
  
  const char* quote = quotes[GetDayInYear(now) % kNumQuotes];

  if (!has_prev_datetime) {
    SetEinkDateTime(now, quote);
    prev_datetime = now;
    has_prev_datetime = true;
  }

  Serial.print("doy=");
  Serial.print(GetDayInYear(now));
  Serial.print(" ");
  Serial.print(now.year(), DEC);
  Serial.print('/');
  Serial.print(now.month(), DEC);
  Serial.print('/');
  Serial.print(now.day(), DEC);
  Serial.print(" (");
  Serial.print(daysOfTheWeek[now.dayOfTheWeek()]);
  Serial.print(") ");
  Serial.print(now.hour(), DEC);
  Serial.print(':');
  Serial.print(now.minute(), DEC);
  Serial.print(':');
  Serial.print(now.second(), DEC);
  Serial.println();

  hours = now.hour();
  minutes = now.minute();
  seconds = now.second();
  // Show the time on the eink by turning it into a numeric
  // value, like 3:30 turns into 330, by multiplying the hour by
  // 100 and then adding the minutes.
  int displayValue = hours * 100 + minutes;

  // Do 24 hour to 12 hour format conversion when required.
  if (!TIME_24_HOUR) {
    // Handle when hours are past 12 by subtracting 12 hours (1200 value).
    if (hours > 12) {
      displayValue -= 1200;
    }
    // Handle hour 0 (midnight) being shown as 12.
    else if (hours == 0) {
      displayValue += 1200;
    }
  }

  // Now print the time value to the eink.
  clockDisplay.print(displayValue, DEC);

  // Add zero padding when in 24 hour mode and it's midnight.
  // In this case the print function above won't have leading 0's
  // which can look confusing.  Go in and explicitly add these zeros.
  if (TIME_24_HOUR && hours == 0) {
    // Pad hour 0.
    clockDisplay.writeDigitNum(1, 0);
    // Also pad when the 10's minute is 0 and should be padded.
    if (minutes < 10) {
      clockDisplay.writeDigitNum(3, 0);
    }
  }

  colonState = !colonState;
  clockDisplay.drawColon(colonState);
  clockDisplay.writeDisplay();

  if (now.day() != prev_datetime.day()) {
    SetEinkDateTime(now, quote);
  }
  prev_datetime = now;

  delay(500);

  /*
  Serial.println("Banner demo");
  eink.clearBuffer();
  eink.setTextSize(3);
  eink.setCursor((eink.width() - 144) / 2, (eink.height() - 24) / 2);
  eink.setTextColor(EPD_BLACK);
  eink.print("Tri");
  eink.setTextColor(EPD_RED);
  eink.print("Color");
  eink.eink();

  delay(15000);

  Serial.println("Color rectangle demo");
  eink.clearBuffer();
  eink.fillRect(eink.width() / 3, 0, eink.width() / 3,
                   eink.height(), EPD_BLACK);
  eink.fillRect((eink.width() * 2) / 3, 0, eink.width() / 3,
                   eink.height(), EPD_RED);
  eink.eink();
  */
}

void SetEinkDateTime(const DateTime& datetime, const char* quote_text) {
  eink.clearBuffer();
  char buf[512];
  snprintf(buf, sizeof(buf), "    %04u-%u-%u %s", 
    datetime.year(), 
    datetime.month(), 
    datetime.day(),
    daysOfTheWeek[datetime.dayOfTheWeek()]);

  eink.setCursor(0, 0);
  eink.setTextSize(2);
  eink.setTextColor(EPD_BLACK);
  eink.print(buf);
  const int line_y = 20;
  eink.drawLine(0, line_y, eink.width(), line_y, EPD_BLACK);
  eink.drawLine(0, line_y+1, eink.width(), line_y+1, EPD_BLACK);

  eink.setTextWrap(true);
  eink.setCursor(0, line_y+5);
  eink.setTextSize(1);

  Serial.print(FormatInLines(quote_text, buf, sizeof(buf), NUM_CHARS_IN_QUOTE_LINE));
  eink.print(buf);

  eink.display();
}