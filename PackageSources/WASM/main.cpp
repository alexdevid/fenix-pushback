#include <MSFS/MSFS.h>
#include <MSFS/MSFS_WindowsTypes.h>
#include <SimConnect.h>
#include <cstdio>
#include <algorithm>
#include "movement.h"
#include "messages.h"
#include "tug.h"

static HANDLE connection = 0;
static Movement* movement = nullptr;
static Tug* tug = nullptr;
static constexpr DWORD motionFrame = 104, simStart = 108, simStop = 109, keyboardTick = 110;
static int keyboardRefreshSeconds = -1;
static double keyClock = 0;
static double lastKey[8] = {-1,-1,-1,-1,-1,-1,-1,-1};
static constexpr DWORD group = 1;
static constexpr const char* keys[] = {
    "VK_NUMPAD5", "VK_NUMPAD4", "VK_NUMPAD6", "VK_NUMPAD0",
    "VK_ADD", "VK_SUBTRACT", "VK_NUMPAD7", "VK_NUMPAD9"
};

static void bindKeys(bool refresh = false) {
    if (refresh) SimConnect_ClearInputGroup(connection, group);
    for (DWORD i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
        const auto id = Straight + i;
        if (SimConnect_MapInputEventToClientEvent_EX1(connection, group, keys[i], id, 0) != S_OK) {
            printf("[PushbackWASM] Mapping failed: %s\n", keys[i]);
        }
    }

    SimConnect_SetInputGroupPriority(connection, group, SIMCONNECT_GROUP_PRIORITY_HIGHEST);
    if (SimConnect_SetInputGroupState(connection, group, SIMCONNECT_STATE_ON) != S_OK)
        notify("Keyboard input activation failed");
    notify("Keyboard bindings refreshed");
}

static void CALLBACK dispatch(SIMCONNECT_RECV* data, DWORD size, void*) {
    if (!movement) return;
    switch (data->dwID) {
        case SIMCONNECT_RECV_ID_ASSIGNED_OBJECT_ID:
            if (tug) tug->assigned(*static_cast<SIMCONNECT_RECV_ASSIGNED_OBJECT_ID*>(data));
            break;
        case SIMCONNECT_RECV_ID_SIMOBJECT_DATA_BYTYPE:
            if (tug) tug->receive(*static_cast<SIMCONNECT_RECV_SIMOBJECT_DATA_BYTYPE*>(data), size);
            break;
        case SIMCONNECT_RECV_ID_EXCEPTION: {
            const auto* error = static_cast<SIMCONNECT_RECV_EXCEPTION*>(data);
            char message[120];
            std::snprintf(message, sizeof(message), "SimConnect exception %u packet=%u index=%u", (unsigned)error->dwException, (unsigned)error->dwSendID, (unsigned)error->dwIndex);
            notify(message);
            break;
        }
        case SIMCONNECT_RECV_ID_EVENT_FRAME: {
            const auto* frame = static_cast<SIMCONNECT_RECV_EVENT_FRAME*>(data);
            if (frame->uEventID == motionFrame && frame->fFrameRate > 0) {
                keyClock += 1.0 / frame->fFrameRate;
                const bool wasActive = movement->isActive();
                const double dt = std::clamp(static_cast<double>(frame->fSimSpeed / frame->fFrameRate), 0.0, 0.1);
                movement->update(dt);
                if (tug && movement->isActive()) {
                    double lat, lon, hdg;
                    movement->pose(lat, lon, hdg);
                    tug->follow(lat, lon, hdg, movement->pushSpeed(), movement->yawRate(), dt);
                } else if (tug && wasActive) tug->depart();
                else if (tug) tug->idle(dt);
            }
            break;
        }
        case SIMCONNECT_RECV_ID_EVENT: {
            const auto id = static_cast<SIMCONNECT_RECV_EVENT*>(data)->uEventID;
            if (id == simStop) {
                clearMessages();
                keyboardRefreshSeconds = -1;
                movement->shutdown();
                if (tug) tug->reset();
                SimConnect_SetInputGroupState(connection, group, SIMCONNECT_STATE_OFF);
                notify("Simulation stopped");
                break;
            }
            if (id == simStart) {
                bindKeys(true);
                keyboardRefreshSeconds = 0;
                if (tug) { tug->reset(); tug->scan(); }
                notify("Simulation started");
                break;
            }
            if (id == keyboardTick) {
                updateMessages();
                if (keyboardRefreshSeconds >= 0) {
                    ++keyboardRefreshSeconds;
                    if (tug && (keyboardRefreshSeconds == 1 || keyboardRefreshSeconds == 5 ||
                        keyboardRefreshSeconds == 15 || keyboardRefreshSeconds == 30 || keyboardRefreshSeconds == 40))
                        tug->scan();
                    if (keyboardRefreshSeconds == 5 || keyboardRefreshSeconds == 40) bindKeys(true);
                    if (keyboardRefreshSeconds >= 40) keyboardRefreshSeconds = -1;
                }
                break;
            }
            if (id >= Straight && id <= Deactivate) {
                double& previous = lastKey[id - Straight];
                if (keyClock - previous < 0.20) break;
                previous = keyClock;
            }
            if (id == Activate && tug && tug->isDeparting()) { userMessage("Wait for tug departure."); break; }
            if (id == Activate) notify("Num 7 received");
            const bool wasActive = movement->isActive();
            movement->command(static_cast<Command>(id));
            if (id == Activate && !wasActive && movement->isActive() && tug) {
                tug->scan();
                double lat, lon, hdg;
                movement->pose(lat, lon, hdg);
                tug->spawn(lat, lon, hdg);
            }
            if (id == Deactivate && tug) tug->cancel();
            break;
        }
    }
}

extern "C" MSFS_CALLBACK void module_init() {
    notify("Module initializing");
    if (SimConnect_Open(&connection, "Pushback WASM prototype", 0, 0, 0, 0) != S_OK) {
        notify("SimConnect open failed");
        return;
    }
    for (DWORD i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
        const auto id = Straight + i;
        if (SimConnect_MapClientEventToSimEvent(connection, id, "") != S_OK ||
            SimConnect_AddClientEventToNotificationGroup(connection, group, id) != S_OK)
            notify("Client event registration failed");
    }
    SimConnect_SetNotificationGroupPriority(connection, group, SIMCONNECT_GROUP_PRIORITY_HIGHEST);
    bindKeys();
    movement = new Movement(connection);
    movement->initialize();
    tug = new Tug(connection);
    tug->initialize();
    SimConnect_SubscribeToSystemEvent(connection, motionFrame, "Frame");
    SimConnect_SubscribeToSystemEvent(connection, simStart, "SimStart");
    SimConnect_SubscribeToSystemEvent(connection, simStop, "SimStop");
    SimConnect_SubscribeToSystemEvent(connection, keyboardTick, "1sec");
    keyboardRefreshSeconds = 0;
    if (SimConnect_CallDispatch(connection, dispatch, nullptr) == S_OK)
        notify("Module initialized");
    else notify("SimConnect dispatch registration failed");
}

extern "C" MSFS_CALLBACK void module_deinit() {
    if (connection) SimConnect_SetInputGroupState(connection, group, SIMCONNECT_STATE_OFF);
    if (movement) movement->shutdown();
    if (tug) tug->reset();
    delete tug;
    tug = nullptr;
    delete movement;
    movement = nullptr;
    if (connection) SimConnect_Close(connection);
    connection = 0;
}
