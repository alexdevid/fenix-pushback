#include "tug.h"
#include "aircraft.h"
#include "messages.h"
#include <cmath>
#include <cstring>
#include <cctype>
#include <cstdio>
#include <cstddef>
#include <cstdlib>
#include <ctime>
#include <algorithm>

namespace {
constexpr DWORD scanDefinition = 120, moveDefinition = 121, releaseRequest = 122, visualDefinition = 123, visualReleaseRequest = 124, visualRemoveRequest = 125, visualVelocityDefinition = 126;
constexpr double rad = 0.0174532925199433;
constexpr double metersPerDegree = 111195.0;
struct VehicleData { char title[256]; double latitude, longitude; };
}

void Tug::initialize() {
    SimConnect_AddToDataDefinition(connection, scanDefinition, "TITLE", nullptr, SIMCONNECT_DATATYPE_STRING256);
    SimConnect_AddToDataDefinition(connection, scanDefinition, "PLANE LATITUDE", "degrees");
    SimConnect_AddToDataDefinition(connection, scanDefinition, "PLANE LONGITUDE", "degrees");
    SimConnect_AddToDataDefinition(connection, moveDefinition, "PLANE LATITUDE", "degrees");
    SimConnect_AddToDataDefinition(connection, moveDefinition, "PLANE LONGITUDE", "degrees");
    SimConnect_AddToDataDefinition(connection, visualDefinition, "PLANE LATITUDE", "degrees");
    SimConnect_AddToDataDefinition(connection, visualDefinition, "PLANE LONGITUDE", "degrees");
    SimConnect_AddToDataDefinition(connection, visualDefinition, "PLANE HEADING DEGREES TRUE", "degrees");
    SimConnect_AddToDataDefinition(connection, visualVelocityDefinition, "VELOCITY BODY Z", "feet per second");
    std::srand(static_cast<unsigned>(std::time(nullptr)));
}

void Tug::scan() {
    if (relocated) return;
    double ground = 0, speed = 0, attached = 0;
    if (!read("SIM ON GROUND", "Bool", ground) || ground != 1 ||
        !read("GROUND VELOCITY", "knots", speed) || std::abs(speed) > 0.5 ||
        !read("PUSHBACK ATTACHED", "Bool", attached) || attached != 0 ||
        !detectAircraft().parkingBrakeSet()) return;
    if (!read("PLANE LATITUDE", "degrees", latitude) ||
        !read("PLANE LONGITUDE", "degrees", longitude) ||
        !read("PLANE HEADING DEGREES TRUE", "degrees", heading) ||
        !read("PUSHBACK CONTACTX", "feet", towX) ||
        !read("PUSHBACK CONTACTZ", "feet", towZ)) return;
    nearestId = 0;
    nearestDistance = 15.0;
    scanning = true;
    ++request;
    if (SimConnect_RequestDataOnSimObjectType(connection, request, scanDefinition, 50, SIMCONNECT_SIMOBJECT_TYPE_GROUND) != S_OK) {
        scanning = false;
        notify("Default tug scan failed");
    }
}

void Tug::receive(const SIMCONNECT_RECV_SIMOBJECT_DATA_BYTYPE& data, DWORD size) {
    if (!scanning || data.dwRequestID != request) return;
    const auto offset = reinterpret_cast<const char*>(&data.dwData) - reinterpret_cast<const char*>(&data);
    if (data.dwDefineCount == 3 && size >= offset + sizeof(VehicleData)) {
        VehicleData vehicle{};
        std::memcpy(&vehicle, &data.dwData, sizeof(vehicle));
        vehicle.title[255] = 0;
        for (char* c = vehicle.title; *c; ++c) *c = static_cast<char>(std::tolower(static_cast<unsigned char>(*c)));
        if (std::strstr(vehicle.title, "aso_pushback") || std::strstr(vehicle.title, "asobo_pushback")) {
            const double dx = (vehicle.longitude - longitude) * metersPerDegree * std::cos(latitude * rad);
            const double dy = (vehicle.latitude - latitude) * metersPerDegree;
            const double right = dx * std::cos(heading * rad) - dy * std::sin(heading * rad);
            const double forward = dx * std::sin(heading * rad) + dy * std::cos(heading * rad);
            const double distance = std::hypot(right - towX * 0.3048, forward - towZ * 0.3048);
            if (data.dwObjectID != visualId && forward > 0 && distance < nearestDistance) {
                nearestId = data.dwObjectID;
                nearestDistance = distance;
            }
        }
    }
    if (data.dwentrynumber >= data.dwoutof) {
        scanning = false;
        relocate();
        // Prepare our visual vehicle at the stand before the user requests pushback.
        spawn(latitude, longitude, heading);
    }
}

void Tug::relocate() {
    if (!nearestId || nearestId == visualId) return;
    double attached = 0;
    if (!read("PUSHBACK ATTACHED", "Bool", attached) || attached != 0) return;
    char message[120];
    std::snprintf(message, sizeof(message), "Default tug %u: %.1f m from towpoint; requesting AI release", (unsigned)nearestId, nearestDistance);
    notify(message);
    if (SimConnect_AIReleaseControl(connection, nearestId, releaseRequest) != S_OK) {
        notify("Default tug AI release rejected");
        return;
    }
    const double cosine = std::cos(latitude * rad);
    if (std::abs(cosine) < 0.001) return;
    const double right = 65.0, forward = towZ * 0.3048 + 30.0;
    const double angle = heading * rad;
    double values[] = {
        latitude + (forward * std::cos(angle) - right * std::sin(angle)) / metersPerDegree,
        longitude + (forward * std::sin(angle) + right * std::cos(angle)) / (metersPerDegree * cosine)
    };
    if (SimConnect_SetDataOnSimObject(connection, moveDefinition, nearestId, 0, 0, sizeof(values), values) == S_OK)
    {
        relocated = true;
        std::snprintf(message, sizeof(message), "Default tug %u relocation requested: %.1fm right, %.1fm forward", (unsigned)nearestId, right, forward);
        notify(message);
    } else notify("Default tug relocation rejected");
}


bool Tug::pose(double lat, double lon, double hdg, double (&values)[3]) const {
    const double cosine = std::cos(lat * rad);
    if (std::abs(cosine) < 0.001) return false;
    const double angle = hdg * rad;
    const double right = visualTowX * 0.3048, forward = visualTowZ * 0.3048;
    values[0] = lat + (forward * std::cos(angle) - right * std::sin(angle)) / metersPerDegree;
    values[1] = lon + (forward * std::sin(angle) + right * std::cos(angle)) / (metersPerDegree * cosine);
    values[2] = std::fmod(hdg + 180.0, 360.0);
    return true;
}

void Tug::spawn(double lat, double lon, double hdg) {
    if (departing || visualId || spawnPending) return;
    if (!read("PUSHBACK CONTACTX", "feet", visualTowX) ||
        !read("PUSHBACK CONTACTZ", "feet", visualTowZ) || visualTowZ <= 0) {
        notify("Visual tug towpoint unavailable");
        return;
    }
    articulation = 0;
    double values[3];
    if (!pose(lat, lon, hdg, values)) return;
    homeLat = values[0];
    homeLon = values[1];
    std::copy(values, values + 3, lastPose);
    SIMCONNECT_DATA_INITPOSITION position{};
    position.Latitude = values[0];
    position.Longitude = values[1];
    position.Heading = values[2];
    position.OnGround = 1;
    position.Airspeed = 0;
    const char* title = std::rand() % 2 ? "ASO_Pushback_Blue" : "ASO_Pushback_White";
    ++createRequest;
    if (SimConnect_AICreateSimulatedObject_EX1(connection, title, "", position, createRequest) == S_OK) {
        spawnPending = true;
        char message[100];
        std::snprintf(message, sizeof(message), "Visual tug requested: %s", title);
        notify(message);
    } else notify("Visual tug spawn request failed");
}

void Tug::assigned(const SIMCONNECT_RECV_ASSIGNED_OBJECT_ID& data) {
    // Only handle requests belonging to the visual tug.
    if (data.dwRequestID <= 1000 || data.dwRequestID > createRequest) return;
    if (!spawnPending || data.dwRequestID != createRequest) {
        SimConnect_AIRemoveObject(connection, data.dwObjectID, visualRemoveRequest);
        return;
    }
    spawnPending = false;
    visualId = data.dwObjectID;
    SimConnect_AIReleaseControl(connection, visualId, visualReleaseRequest);
    notify("Visual tug spawned");
}

void Tug::writeVisual(const double (&values)[3], double speed) {
    double position[3];
    std::copy(values, values + 3, position);
    SimConnect_SetDataOnSimObject(connection, visualDefinition, visualId, 0, 0, sizeof(position), position);
    SimConnect_SetDataOnSimObject(connection, visualVelocityDefinition, visualId, 0, 0, sizeof(speed), &speed);
    std::copy(values, values + 3, lastPose);
}

void Tug::follow(double lat, double lon, double hdg, double speed, double yaw, double dt) {
    if (!visualId || departing) return;
    double values[3];
    if (!pose(lat, lon, hdg, values)) return;
    const double lateral = visualTowZ * yaw;
    const double targetAngle = speed > 0.05 ? -std::atan2(lateral, speed) / rad : 0;
    const double target = std::clamp(targetAngle, -45.0, 45.0);
    articulation += std::clamp(target - articulation, -10.0 * dt, 10.0 * dt);
    values[2] = std::fmod(values[2] + articulation + 360.0, 360.0);
    writeVisual(values, std::hypot(speed, lateral));
}

void Tug::depart(bool announce) {
    if (!visualId) { remove(); if (announce) userWarning("Tug unavailable. Check the area before taxiing."); return; }
    if (departing) return;
    departing = true;
    announceClearance = announce;
    clearance = departureTime = departureSpeed = 0;
    notify("Tug departing");
}

void Tug::updateDeparture(double dt) {
    if (!visualId) { departing = false; return; }
    departureTime += dt;
    if (departureTime > 120.0) { remove(); return; }
    double lat = lastPose[0], lon = lastPose[1], hdg = lastPose[2];
    const double cosine = std::cos(lat * rad);
    if (std::abs(cosine) < 0.001) { remove(); return; }
    const double dx = (homeLon - lon) * metersPerDegree * cosine;
    const double dy = (homeLat - lat) * metersPerDegree;
    const double distance = std::hypot(dx, dy);

    double targetSpeed = -2.2; // Reverse away from the aircraft first, in meters per second.
    if (clearance >= 5.0) {
        if (distance < 1.0) {
            if (announceClearance) userMessage("Tug disconnected. Have a good flight!");
            remove();
            return;
        }
        const double targetHeading = std::atan2(dx, dy) / rad;
        const double error = std::fmod(targetHeading - hdg + 540.0, 360.0) - 180.0;
        hdg = std::fmod(hdg + std::clamp(error, -25.0 * dt, 25.0 * dt) + 360.0, 360.0);
        targetSpeed = std::abs(error) > 60.0 ? 0.65 : std::clamp(distance, 0.5, 3.0);
    }
    departureSpeed += std::clamp(targetSpeed - departureSpeed, -2.0 * dt, 2.0 * dt);
    const double step = departureSpeed * dt;
    clearance += std::abs(step);
    double values[] = {
        lat + step * std::cos(hdg * rad) / metersPerDegree,
        lon + step * std::sin(hdg * rad) / (metersPerDegree * cosine),
        hdg
    };
    writeVisual(values, departureSpeed / 0.3048);
    if (announceClearance && clearance >= 8.0) {
        announceClearance = false;
        userMessage("Tug disconnected. Have a good flight!");
    }
}

void Tug::idle(double dt) {
    if (departing) { updateDeparture(dt); return; }
    if (!visualId) return;
    double lat, lon, hdg, ground, speed;
    if (!read("SIM ON GROUND", "Bool", ground) || ground != 1 ||
        !read("GROUND VELOCITY", "knots", speed)) return;
    if (std::abs(speed) > 0.5) { remove(); return; }
    if (read("PLANE LATITUDE", "degrees", lat) && read("PLANE LONGITUDE", "degrees", lon) &&
        read("PLANE HEADING DEGREES TRUE", "degrees", hdg)) follow(lat, lon, hdg, 0, 0, dt);
}
void Tug::remove() {
    departing = false;
    announceClearance = false;
    spawnPending = false;
    if (!visualId) return;
    SimConnect_AIRemoveObject(connection, visualId, visualRemoveRequest);
    visualId = 0;
    notify("Visual tug removal requested");
}

void Tug::reset() {
    cancel();
    remove();
    relocated = false;
}
