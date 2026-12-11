#include <MSFS/MSFS.h>
#include <MSFS/MSFS_Vars.h>
#include <cmath>
#include <cstring>
#include <cctype>
#include "aircraft.h"
#include "aircraft/fenix.h"
#include "aircraft/inibuilds.h"

bool read(const char* name, const char* unit, double& value) {
    return fsVarsAVarGet(fsVarsGetAVarId(name), fsVarsGetUnitId(unit), {}, &value) == FS_VAR_ERROR_NONE && std::isfinite(value);
}

bool readLVar(const char* name, double& value) {
    const auto id = fsVarsGetLVarId(name);
    return id != FS_VAR_INVALID_ID &&
        fsVarsLVarGet(id, fsVarsGetUnitId("number"), &value) == FS_VAR_ERROR_NONE && std::isfinite(value);
}

bool Aircraft::parkingBrakeSet() const {
    double brake = 0;
    return read("BRAKE PARKING POSITION", "Bool", brake) && brake == 1;
}

const Aircraft& detectAircraft() {
    static const Aircraft generic;
    static const Fenix fenix;
    static const IniBuilds ini;
    char title[256]{};
    if (fsVarsAVarBufferGet(fsVarsGetAVarId("TITLE"), fsVarsGetUnitId("string"), {}, title, sizeof(title) - 1) == FS_VAR_ERROR_NONE) {
        for (char* c = title; *c; ++c) *c = static_cast<char>(std::tolower(static_cast<unsigned char>(*c)));
        if (std::strstr(title, "fenix") || std::strstr(title, "fnx")) return fenix;
    }
    double value = 0;
    if (readLVar("INI_GPU_AVAIL", value)) return ini;
    return generic;
}
