#pragma once

#include <stdint.h>
#include <stddef.h>

namespace cw {

struct GpsStatus {
    bool     hasFix         = false;    // True when currently receiving a valid live fix
    bool     hasGrid        = false;    // True once any valid grid square is known (live, cached, or override)
    bool     overrideActive = false;    // True when user manually overrides QTH (curbs LoRa/GPS power)
    bool     hasTime        = false;
    uint8_t  satellites  = 0;
    double   latitude    = 0.0;
    double   longitude   = 0.0;
    float    altitudeM   = 0.0f;
    float    hdop        = 99.9f;
    char     grid[7]     = "------";   // 6-char Maidenhead (e.g. "CM87ss")
    char     utcDate[9]  = "";         // YYYYMMDD (ADIF QSO_DATE)
    char     utcTime[7]  = "";         // HHMMSS   (ADIF TIME_ON)
    uint32_t sentencesRx = 0;          // Total valid NMEA sentences parsed
};

// Converts WGS84 latitude (-90..+90) and longitude (-180..+180)
// to a 6-character Maidenhead Grid Square (e.g., "CM87ss").
void latLonToMaidenhead(double lat, double lon, char outGrid[7]);

// Lightweight, zero-dependency NMEA-0183 parser ($GxRMC & $GxGGA).
class GpsQthParser {
public:
    void feedChar(char c);
    void feedString(const char* s);

    // Seed with a previously saved grid square from NVS before live GPS locks
    void setCachedGrid(const char* grid);

    // Enable/disable manual QTH override (freezes grid and ignores NMEA position updates)
    void setOverride(bool enabled, const char* manualGrid = nullptr);

    const GpsStatus& status() const { return status_; }

private:
    void processSentence(const char* line);
    void parseRmc(const char* fields[], int count);
    void parseGga(const char* fields[], int count);
    static bool verifyChecksum(const char* line);
    static bool parseNmeaCoord(const char* dmStr, char hemi, double& outDeg);

    char      lineBuf_[128] = {};
    size_t    lineLen_      = 0;
    bool      inSentence_   = false;
    GpsStatus status_;
};

}  // namespace cw
