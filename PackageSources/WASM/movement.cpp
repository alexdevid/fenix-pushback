#include "movement.h"
#include "aircraft.h"
#include "messages.h"
#include <MSFS/MSFS_Events.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

static constexpr DWORD motionDefinition = 105, pitchDefinition = 106, positionDefinition = 111;
void Movement::holdPosition() {
    double frozen = 0;
    if (!read("IS LATITUDE LONGITUDE FREEZE ON", "Bool", frozen) || frozen != 0) return;
    FsVarParamVariant value{};
    value.type = FsVarParamTypeInteger;
    value.intValue = 1;
    fsEventsTriggerKeyEvent(KEY_FREEZE_LATITUDE_LONGITUDE_SET, {1, &value});
    positionHeld = true;
}

void Movement::releasePosition() {
    if (!positionHeld) return;
    FsVarParamVariant value{};
    value.type = FsVarParamTypeInteger;
    value.intValue = 0;
    fsEventsTriggerKeyEvent(KEY_FREEZE_LATITUDE_LONGITUDE_SET, {1, &value});
    positionHeld = false;
}

bool Movement::beginPositionControl() {
    if (!read("PLANE LATITUDE", "degrees", latitude) ||
        !read("PLANE LONGITUDE", "degrees", longitude) ||
        !read("PLANE HEADING DEGREES TRUE", "degrees", heading)) return false;
    holdPosition();
    if (!positionHeld) return false;
    return true;
}

bool Movement::updatePosition(double dt) {
    constexpr double radians = 0.0174532925199433;
    constexpr double earthRadiusFeet = 20902231.0;
    const double angle = (heading + yaw * dt / radians * 0.5) * radians;
    const double distance = -speed * dt;
    const double cosine = std::cos(latitude * radians);
    if (std::abs(cosine) < 0.001) return false;
    latitude += distance * std::cos(angle) / earthRadiusFeet / radians;
    longitude += distance * std::sin(angle) / (earthRadiusFeet * cosine) / radians;
    longitude = std::fmod(longitude + 540.0, 360.0) - 180.0;
    heading = std::fmod(heading + yaw * dt / radians + 360.0, 360.0);
    double values[] = {latitude, longitude, heading};
    return SimConnect_SetDataOnSimObject(connection, positionDefinition, SIMCONNECT_OBJECT_ID_USER_AIRCRAFT,
        0, 0, sizeof(values), values) == S_OK;
}

void Movement::shutdown() {
    releasePosition();
    phase = Phase::Idle;
    disconnectRequested = false;
    aircraft = nullptr;
}

bool Movement::writePitch(double pitch) {
    return SimConnect_SetDataOnSimObject(connection, pitchDefinition, SIMCONNECT_OBJECT_ID_USER_AIRCRAFT,
        0, 0, sizeof(pitch), &pitch) == S_OK;
}

bool Movement::equipmentClear(const Aircraft& aircraft) {
    if (aircraft.gpuConnected()) { userWarning("Please disconnect external power."); return false; }
    if (aircraft.chocksEnabled()) { userWarning("Please remove wheel chocks."); return false; }
    return true;
}
bool Movement::writeMotion(double speed, double yaw) {
    double values[] = {-speed, yaw};
    return SimConnect_SetDataOnSimObject(connection, motionDefinition, SIMCONNECT_OBJECT_ID_USER_AIRCRAFT,
        0, 0, sizeof(values), values) == S_OK;
}

void Movement::update(double dt) {
    if (!isActive()) return;
    double ground = 0, attached = 0;
    if (!read("SIM ON GROUND", "Bool", ground) || ground != 1 ||
        !read("PUSHBACK ATTACHED", "Bool", attached) || attached != 0) {
        releasePosition();
        phase = Phase::Idle;
        disconnectRequested = false;
        userWarning("Pushback interrupted.");
        return;
    }
    const bool parked = aircraft->parkingBrakeSet();
    const bool brakeReleased = previousParked && !parked;
    previousParked = parked;
    if (phase == Phase::Connecting && (!parked || !equipmentClear(*aircraft))) {
        if (!parked) userWarning("Please keep parking brakes set while connecting.");
        phase = Phase::Disconnecting;
    }

    const bool lowering = phase == Phase::Disconnecting;
    const double targetLift = lowering ? 0.0 : 1.2;
    noseLift += std::clamp(targetLift - noseLift, -0.5 * dt, 0.5 * dt);
    // MSFS pitch SimVar is negative for nose-up attitude.
    if (!writePitch(basePitch - noseLift)) {
        userWarning("Unable to control nose lift. Please set parking brakes.");
        releasePosition();
        phase = Phase::Idle;
        disconnectRequested = false;
        writeMotion(0, 0);
        return;
    }
    if (lowering && noseLift <= 0) {
        writeMotion(0, 0);
        releasePosition();
        phase = Phase::Idle;
        return;
    }
    if (phase == Phase::Connecting && noseLift >= 1.19) {
        double actualPitch = 0;
        if (read("PLANE PITCH DEGREES", "degrees", actualPitch) &&
            std::abs(actualPitch - (basePitch - 1.2)) <= 0.15) {
            if ((readyWait += dt) >= 3.0) {
                phase = Phase::Ready;
                userMessage("Ready for pushback. Release parking brakes.");
            }
        } else if ((liftWait += dt) >= 5.0) {
            userWarning("Nose lift confirmation timed out.");
            phase = Phase::Disconnecting;
        }
    }
    if (brakeReleased && phase == Phase::Ready && equipmentClear(*aircraft)) {
        turn = 0;
        phase = Phase::Moving;
        userMessage("Commencing pushback. You may start engines.");
    } else if (brakeReleased && phase == Phase::Stopped) {
        userWarning("Tug still connected. Resume push or set parking brakes to disconnect.");
    }
    if (phase == Phase::Moving && (parked || !equipmentClear(*aircraft))) phase = Phase::Stopping;
    const bool moving = phase == Phase::Moving;
    const double target = moving ? requestedSpeed : 0;
    speed += std::clamp(target - speed, -4.0 * dt, 2.0 * dt);
    const double yawTarget = moving ? turn * speed * 0.012 : 0;
    yaw += std::clamp(yawTarget - yaw, -0.15 * dt, 0.15 * dt);
    if (parked) speed = yaw = 0;

    // Frozen horizontal position is authoritative; velocity supports wheel animation.
    if (!updatePosition(dt)) {
        speed = yaw = 0;
        phase = Phase::Disconnecting;
        disconnectRequested = false;
        userWarning("Position control lost. Please set parking brakes.");
    }
    if (!writeMotion(speed, 0)) {
        releasePosition();
        phase = Phase::Idle;
        disconnectRequested = false;
        userWarning("Pushback interrupted. Please set parking brakes.");
        return;
    }
    if (phase == Phase::Stopping && speed <= 0.01 && std::abs(yaw) <= 0.001) {
        phase = Phase::Stopped;
        userMessage(parked ? "Pushback stopped. Parking brakes confirmed." : "Pushback stopped. Please set parking brakes.");
    }
}

void Movement::command(Command id) {
    if (id < Straight || id > Deactivate) return;
    if (id == Activate && isActive()) return;
    if (id != Activate && !isActive()) return;
    if (phase == Phase::Disconnecting) return;

    double ground, groundSpeed, attached;
    if (!read("SIM ON GROUND", "Bool", ground) ||
        !read("GROUND VELOCITY", "knots", groundSpeed) ||
        !read("PUSHBACK ATTACHED", "Bool", attached)) {
        userWarning("Unable to read aircraft state.");
        return;
    }
    if (ground != 1 || attached != 0) {
        if (id == Activate) userWarning("Pushback unavailable.");
        return;
    }

    const Aircraft& profile = isActive() ? *aircraft : detectAircraft();
    const bool parked = profile.parkingBrakeSet();

    if (id == Activate) {
        if (!parked) { userWarning("Please set parking brakes before calling pushback."); return; }
        if (!equipmentClear(profile)) return;
        if (std::abs(groundSpeed) > 0.5) { userWarning("Please stop the aircraft before calling pushback."); return; }
        if (!read("PLANE PITCH DEGREES", "degrees", basePitch)) { userWarning("Unable to read aircraft pitch."); return; }
        if (!beginPositionControl()) { userWarning("Position control unavailable."); return; }
        noseLift = liftWait = readyWait = speed = yaw = 0;
        requestedSpeed = 3;
        turn = 0;
        disconnectRequested = false;
        previousParked = true;
        phase = Phase::Connecting;
        aircraft = &profile;
        userMessage("Connecting tug. Stand by.");
        return;
    }
    if (phase == Phase::Connecting) return;
    if (id == Deactivate) {
        if (phase == Phase::Moving || phase == Phase::Stopping || !parked) {
            userWarning("Stop pushback and set parking brakes before disconnecting.");
            return;
        }
        disconnectRequested = true;
        phase = Phase::Disconnecting;
        userMessage("Parking brakes confirmed. Disconnecting tug.");
        return;
    }
    if (id == Stop) {
        if (phase == Phase::Moving) phase = Phase::Stopping;
        return;
    }
    if (phase == Phase::Stopping) return;

    if (id >= Straight && id <= Right) {
        if (phase != Phase::Moving && id != Straight) return;
        if (parked) {
            if (id == Straight) userWarning("Please release parking brakes.");
            return;
        }
        if (!equipmentClear(profile)) return;
        turn = id == Left ? -1 : id == Right ? 1 : 0;
        if (phase == Phase::Ready) userMessage("Commencing pushback. You may start engines.");
        else if (phase == Phase::Stopped) userMessage("Resuming pushback.");
        phase = Phase::Moving;
    }
    if (phase != Phase::Moving && phase != Phase::Stopped) return;
    if (id == Faster) requestedSpeed = std::clamp(requestedSpeed + 1, 1.0, 6.0);
    if (id == Slower) requestedSpeed = std::clamp(requestedSpeed - 1, 1.0, 6.0);
}
void Movement::initialize() {
    SimConnect_AddToDataDefinition(connection, motionDefinition, "VELOCITY BODY Z", "feet per second");
    SimConnect_AddToDataDefinition(connection, motionDefinition, "ROTATION VELOCITY BODY Y", "radians per second");
    SimConnect_AddToDataDefinition(connection, pitchDefinition, "PLANE PITCH DEGREES", "degrees");
    SimConnect_AddToDataDefinition(connection, positionDefinition, "PLANE LATITUDE", "degrees");
    SimConnect_AddToDataDefinition(connection, positionDefinition, "PLANE LONGITUDE", "degrees");
    SimConnect_AddToDataDefinition(connection, positionDefinition, "PLANE HEADING DEGREES TRUE", "degrees");
}
