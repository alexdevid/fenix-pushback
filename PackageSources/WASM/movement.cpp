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
    active = moving = ready = liftRequested = lowering = false;
    aircraft = nullptr;
}

bool Movement::writePitch(double pitch) {
    return SimConnect_SetDataOnSimObject(connection, pitchDefinition, SIMCONNECT_OBJECT_ID_USER_AIRCRAFT,
        0, 0, sizeof(pitch), &pitch) == S_OK;
}

bool Movement::equipmentClear(const Aircraft& aircraft) {
    if (aircraft.gpuConnected()) { userMessage("Please disconnect ground power before moving."); return false; }
    if (aircraft.chocksEnabled()) { userMessage("Please remove wheel chocks before moving."); return false; }
    return true;
}
bool Movement::writeMotion(double speed, double yaw) {
    double values[] = {-speed, yaw};
    return SimConnect_SetDataOnSimObject(connection, motionDefinition, SIMCONNECT_OBJECT_ID_USER_AIRCRAFT,
        0, 0, sizeof(values), values) == S_OK;
}

void Movement::update(double dt) {
    if (!active) return;
    double ground = 0, attached = 0;
    if (!read("SIM ON GROUND", "Bool", ground) || ground != 1 ||
        !read("PUSHBACK ATTACHED", "Bool", attached) || attached != 0) {
        releasePosition();
        active = moving = false;
        userMessage("Experimental movement ended");
        return;
    }
    const bool parked = aircraft->parkingBrakeSet();
    if (!ready && !lowering && (!parked || !equipmentClear(*aircraft))) {
        if (!parked) userMessage("Please set parking brakes during nose lift.");
        moving = false;
        lowering = true;
    }
    if (liftRequested || noseLift > 0 || lowering) {
        const double targetLift = lowering ? 0.0 : 1.2;
        noseLift += std::clamp(targetLift - noseLift, -0.5 * dt, 0.5 * dt);
        // MSFS pitch SimVar is negative for nose-up attitude.
        if (!writePitch(basePitch - noseLift)) {
            moving = false;
            lowering = true;
            userMessage("Nose lift write failed");
            releasePosition();
            active = false;
            writeMotion(0, 0);
            return;
        } else if (lowering && noseLift <= 0) {
            writeMotion(0, 0);
            releasePosition();
            active = moving = liftRequested = lowering = false;
            userMessage("Experimental movement ended");
            return;
        }
    }
    if (!ready && !lowering && noseLift >= 1.19) {
        double actualPitch = 0;
        if (read("PLANE PITCH DEGREES", "degrees", actualPitch) &&
            std::abs(actualPitch - (basePitch - 1.2)) <= 0.15) {
            ready = true;
            userMessage("Ready for pushback. Release parking brakes.");
        } else if ((liftWait += dt) >= 5.0) {
            userMessage("Nose lift confirmation timed out.");
            lowering = true;
        }
    }
    if (moving && !equipmentClear(*aircraft)) moving = false;
    if (parked) moving = false;
    const double target = moving && ready ? requestedSpeed : 0;
    speed += std::clamp(target - speed, -4.0 * dt, 2.0 * dt);
    const double yawTarget = moving ? turn * speed * 0.012 : 0;
    yaw += std::clamp(yawTarget - yaw, -0.15 * dt, 0.15 * dt);
    if (parked) speed = yaw = 0;
    // Frozen horizontal position is authoritative; velocity supports wheel animation.
    if (!updatePosition(dt)) {
        moving = false;
        speed = yaw = 0;
        lowering = true;
        userMessage("Position write failed. Please set parking brakes.");
    }
    if (!writeMotion(speed, 0)) {
        releasePosition();
        active = moving = false;
        userMessage("Experimental motion write failed");
    }
}

void Movement::command(Command id) {
    if (id < Straight || id > Deactivate) return;
    double ground, groundSpeed, attached;
    if (!read("SIM ON GROUND", "Bool", ground) || !read("GROUND VELOCITY", "knots", groundSpeed) ||
        !read("PUSHBACK ATTACHED", "Bool", attached)) {
        userMessage("State read failed");
        return;
    }
    if (ground != 1 || attached != 0) {
        if (id == Activate) {
            char message[120];
            std::snprintf(message, sizeof(message), "Pushback unavailable: on ground=%.0f native tug attached=%.0f", ground, attached);
            notify(message);
        }
        return;
    }
    const Aircraft& profile = active ? *aircraft : detectAircraft();
    const bool parked = profile.parkingBrakeSet();

    if (id == Activate) {
        if (!parked) { userMessage("Please set parking brakes before starting."); return; }
        if (!equipmentClear(profile)) return;
        if (!active && std::abs(groundSpeed) <= 0.5) {
            if (!read("PLANE PITCH DEGREES", "degrees", basePitch)) { userMessage("Pitch read failed"); return; }
            if (!beginPositionControl()) { userMessage("Position control unavailable."); return; }
            noseLift = 0;
            liftRequested = true;
            lowering = ready = false;
            liftWait = 0;
            active = true;
            aircraft = &profile;
            moving = false;
            speed = yaw = 0;
            requestedSpeed = 3;
            turn = 0;
            userMessage("Lifting nose. Keep parking brakes set.");
        }
        return;
    }
    if (!active) return;
    if (id == Deactivate) {
        if (parked && speed <= 0.01) {
            moving = false;
            lowering = true;
        }
        return;
    }
    if (id == Stop) {
        moving = false;
        userMessage("Pushback stopped. Please set parking brakes.");
        return;
    }
    if (!ready || parked || lowering) return;
    if (id >= Straight && id <= Right) {
        if (!equipmentClear(profile)) return;
        turn = id == Left ? -1 : id == Right ? 1 : 0;
        if (!moving) userMessage("Pushback started");
        moving = true;
    }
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









