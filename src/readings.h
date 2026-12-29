#pragma once
namespace trip {
// Named fields only. Padding, position and configuration identifiers stay out.
struct Record {
  int light0;
  unsigned char light4, tyre[4], pad[3];
  int fuelUnit, speedUnit, distanceUnit;
  int averageFuel, averageSpeed, currentFuel, range;
};
struct Extension {
  unsigned char doors[5], windows[4], roof, climate[2], air, pad;
};
static_assert(sizeof(Record)==40 && sizeof(Extension)==14,"IHU 3.2 car signal layout");
enum Field {
  LIGHT0,LIGHT4,TYRE1,TYRE2,TYRE3,TYRE4,
  DOOR1,DOOR2,DOOR3,DOOR4,TAILGATE,WINDOW1,WINDOW2,WINDOW3,WINDOW4,ROOF,
  CLIMATE1,CLIMATE2,AIR,TEMP_UNIT,CLOCK_FORMAT,SPEED_UNIT,SPEED,HEADING,
  EST_SPEED,EST_MEAN_X10,EST_PEAK,MOTION_COUNT,FUEL_STATE,MEAN_FUEL_STATE,FIELDS
};
static const char *const names[]={
  "light0_raw","light4_raw","tyre1_raw","tyre2_raw","tyre3_raw","tyre4_raw",
  "door1_raw","door2_raw","door3_raw","door4_raw","tailgate_raw",
  "window1_raw","window2_raw","window3_raw","window4_raw","roof_raw",
  "climate1_raw","climate2_raw","air_raw","temp_unit","clock_format","locale_speed_unit",
  "speed_raw","heading_raw",
  "speed_kmh_est","test_avg_kmh_x10_est","test_peak_kmh_est","test_speed_samples","current_fuel_state","avg_fuel_state"
};
static_assert(sizeof names/sizeof *names==FIELDS && FIELDS<32,"field names and mask");
enum FuelField { CURRENT=1, AVERAGE=2, UNIT=4 };
struct Fuel {
  int status, current, average, unit;
  unsigned present;
  bool has(FuelField field) const { return status==1 && (present&field); }
};
struct Extra {
  Fuel aps;
  int values[FIELDS];
  unsigned mask;
  int extensionStatus,motionStatus;
  void put(int field,int value) { values[field]=value; mask|=1u<<field; }
  bool has(int field) const { return (mask>>field)&1; }
};
}
