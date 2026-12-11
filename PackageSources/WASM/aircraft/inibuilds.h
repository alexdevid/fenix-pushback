#pragma once
#include "../aircraft.h"

class IniBuilds final : public Aircraft {
public:
    bool gpuConnected() const override;
};
