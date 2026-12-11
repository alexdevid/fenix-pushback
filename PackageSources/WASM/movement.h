#pragma once
#include <MSFS/MSFS.h>
#include <MSFS/MSFS_WindowsTypes.h>
#include <SimConnect.h>

enum Command : DWORD { Straight = 10, Left, Right, Stop, Faster, Slower, Activate, Deactivate };

class Aircraft;
class Movement {
public:
    explicit Movement(HANDLE connection) : connection(connection) {}
    void initialize();
    void shutdown();
    void update(double dt);
    void command(Command id);
    bool isActive() const { return phase != Phase::Idle; }
    bool isDisconnecting() const { return phase == Phase::Disconnecting; }
    bool departureRequested() const { return disconnectRequested; }
    double pushSpeed() const { return speed; }
    double yawRate() const { return yaw; }
    void pose(double& lat, double& lon, double& hdg) const { lat = latitude; lon = longitude; hdg = heading; }

private:
    HANDLE connection;
    const Aircraft* aircraft = nullptr;
    enum class Phase { Idle, Connecting, Ready, Moving, Stopping, Stopped, Disconnecting };
    Phase phase = Phase::Idle;
    bool disconnectRequested = false;
    bool previousParked = true;
    double speed = 0, yaw = 0, requestedSpeed = 3;
    int turn = 0;
    double basePitch = 0, noseLift = 0;

    double liftWait = 0, readyWait = 0;


    bool positionHeld = false;
    double latitude = 0, longitude = 0, heading = 0;
    bool beginPositionControl();
    bool updatePosition(double dt);
    void holdPosition();
    void releasePosition();
    bool writePitch(double pitch);
    bool writeMotion(double speed, double yaw);
    bool equipmentClear(const Aircraft& aircraft);
};
