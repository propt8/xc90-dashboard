#pragma once
namespace trip {
// Named fields only. Padding, position and configuration identifiers stay out.
struct Record {
  int light0;
  unsigned char light4, tyre[4], pad[3];
  int fuelUnit, speedUnit, distanceUnit;
  int averageFuel, averageSpeed, currentFuel, range;
};
static_assert(sizeof(Record)==40,"IHU 3.2 car signal layout");
enum FuelField { CURRENT=1, AVERAGE=2, UNIT=4 };
struct Fuel {
  int status, current, average, unit;
  unsigned present;
  bool has(FuelField field) const { return status==1 && (present&field); }
};
}
