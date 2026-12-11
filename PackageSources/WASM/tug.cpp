#include "tug.h"
#include "aircraft.h"
#include "messages.h"
#include <cmath>
#include <cstring>
#include <cctype>
#include <cstdio>
#include <cstddef>

namespace {
constexpr DWORD scanDefinition = 120, moveDefinition = 121, releaseRequest = 122;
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
            if (forward > 0 && distance < nearestDistance) {
                nearestId = data.dwObjectID;
                nearestDistance = distance;
            }
        }
    }
    if (data.dwentrynumber >= data.dwoutof) {
        scanning = false;
        relocate();
    }
}

void Tug::relocate() {
    if (!nearestId) return;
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

