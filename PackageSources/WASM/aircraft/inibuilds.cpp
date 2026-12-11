#include "inibuilds.h"

bool IniBuilds::gpuConnected() const {
    double value = 0;
    return readLVar("INI_GPU_AVAIL", value) && value != 0;
}
