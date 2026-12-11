#include "fenix.h"

bool Fenix::parkingBrakeSet() const {
    double value = 0;
    return readLVar("S_MIP_PARKING_BRAKE", value) && value == 1;
}

bool Fenix::gpuConnected() const {
    double config = 0, anim = 0;
    return (readLVar("B_CONFIG_GPU", config) && config != 0) ||
           (readLVar("A320_Ground_Power_Anim", anim) && anim != 0);
}

bool Fenix::chocksEnabled() const {
    double value = 0;
    return readLVar("B_CONFIG_CHOCKS", value) && value != 0;
}
