#pragma once
#include "../aircraft.h"

class Fenix final : public Aircraft {
public:
    bool parkingBrakeSet() const override;
    bool gpuConnected() const override;
    bool chocksEnabled() const override;
};
