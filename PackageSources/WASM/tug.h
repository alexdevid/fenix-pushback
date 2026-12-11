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
    void reset();
    void spawn(double lat, double lon, double hdg);
    void assigned(const SIMCONNECT_RECV_ASSIGNED_OBJECT_ID& data);
    void follow(double lat, double lon, double hdg, double speed = 0, double yaw = 0, double dt = 0.016);
    void idle(double dt);
    void depart(bool announce);
    bool isDeparting() const { return departing; }
    void remove();

private:
    HANDLE connection;
    bool scanning = false, relocated = false;
    DWORD request = 200;
    DWORD nearestId = 0;
    DWORD visualId = 0, createRequest = 1000;
    bool spawnPending = false;
    double visualTowX = 0, visualTowZ = 0;
    double articulation = 0;
    double homeLat = 0, homeLon = 0;
    double lastPose[3]{};
    bool departing = false, announceClearance = false;
    double clearance = 0, departureTime = 0, departureSpeed = 0;
    void updateDeparture(double dt);
    void writeVisual(const double (&values)[3], double speed);
    bool pose(double lat, double lon, double hdg, double (&values)[3]) const;
    double latitude = 0, longitude = 0, heading = 0, towX = 0, towZ = 0, nearestDistance = 0;
    void relocate();
};
