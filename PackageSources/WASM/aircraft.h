#pragma once

bool read(const char* name, const char* unit, double& value);
bool readLVar(const char* name, double& value);

class Aircraft {
public:
    virtual bool parkingBrakeSet() const;
    virtual bool gpuConnected() const { return false; }
    virtual bool chocksEnabled() const { return false; }
    virtual ~Aircraft() = default;
};

const Aircraft& detectAircraft();
