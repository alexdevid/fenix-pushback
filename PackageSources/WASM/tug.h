#pragma once
#include <MSFS/MSFS.h>
#include <MSFS/MSFS_WindowsTypes.h>
#include <SimConnect.h>

class Tug {
public:
    explicit Tug(HANDLE connection) : connection(connection) {}
    void initialize();
    void scan();
    void receive(const SIMCONNECT_RECV_SIMOBJECT_DATA_BYTYPE& data, DWORD size);
    void cancel() { scanning = false; } 
    void reset() { scanning = relocated = false; }

private:
    HANDLE connection;
    bool scanning = false, relocated = false;
    DWORD request = 200;
    DWORD nearestId = 0;
    double latitude = 0, longitude = 0, heading = 0, towX = 0, towZ = 0, nearestDistance = 0;
    void relocate();
};

