#include "gps_qth.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace cw {

void latLonToMaidenhead(double lat, double lon, char outGrid[7]) {
    if (!outGrid) return;
    if (lat < -90.0) lat = -90.0;
    if (lat > 89.999999) lat = 89.999999;
    while (lon < -180.0) lon += 360.0;
    while (lon >= 180.0) lon -= 360.0;

    double adjLon = lon + 180.0;
    double adjLat = lat + 90.0;

    int fieldLon = static_cast<int>(adjLon / 20.0);
    int fieldLat = static_cast<int>(adjLat / 10.0);

    double remLon = adjLon - fieldLon * 20.0;
    double remLat = adjLat - fieldLat * 10.0;

    int sqLon = static_cast<int>(remLon / 2.0);
    int sqLat = static_cast<int>(remLat / 1.0);

    remLon -= sqLon * 2.0;
    remLat -= sqLat * 1.0;

    int subLon = static_cast<int>(remLon * 12.0);  // 2 deg / 24 = 1/12 deg
    int subLat = static_cast<int>(remLat * 24.0);  // 1 deg / 24

    if (subLon < 0) subLon = 0;
    if (subLon > 23) subLon = 23;
    if (subLat < 0) subLat = 0;
    if (subLat > 23) subLat = 23;

    outGrid[0] = static_cast<char>('A' + fieldLon);
    outGrid[1] = static_cast<char>('A' + fieldLat);
    outGrid[2] = static_cast<char>('0' + sqLon);
    outGrid[3] = static_cast<char>('0' + sqLat);
    outGrid[4] = static_cast<char>('a' + subLon);
    outGrid[5] = static_cast<char>('a' + subLat);
    outGrid[6] = '\0';
}

int8_t estimateTzOffsetHours(double lonDeg) {
    int tz = static_cast<int>(floor(lonDeg / 15.0 + 0.5));
    if (tz < -12) tz = -12;
    if (tz > 14)  tz = 14;
    return static_cast<int8_t>(tz);
}

bool maidenheadToApproxLon(const char* grid, double& outLon) {
    if (!grid || strlen(grid) < 4) return false;
    char f0 = static_cast<char>(toupper(static_cast<unsigned char>(grid[0])));
    char f2 = grid[2];
    if (f0 < 'A' || f0 > 'R' || f2 < '0' || f2 > '9') return false;
    outLon = (static_cast<double>(f0 - 'A') * 20.0) + (static_cast<double>(f2 - '0') * 2.0) + 1.0 - 180.0;
    return true;
}

bool GpsQthParser::verifyChecksum(const char* line) {
    if (!line || line[0] != '$') return false;
    const char* star = strchr(line, '*');
    if (!star || star[1] == '\0' || star[2] == '\0') return false;

    uint8_t calc = 0;
    for (const char* p = line + 1; p < star; ++p) {
        calc ^= static_cast<uint8_t>(*p);
    }

    auto hexVal = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        return -1;
    };
    int hi = hexVal(star[1]);
    int lo = hexVal(star[2]);
    if (hi < 0 || lo < 0) return false;

    uint8_t expected = static_cast<uint8_t>((hi << 4) | lo);
    return (calc == expected);
}

bool GpsQthParser::parseNmeaCoord(const char* dmStr, char hemi, double& outDeg) {
    if (!dmStr || dmStr[0] == '\0') return false;
    double raw = atof(dmStr);
    if (raw == 0.0 && dmStr[0] != '0') return false;

    int deg = static_cast<int>(raw / 100.0);
    double mins = raw - (deg * 100.0);
    double res = static_cast<double>(deg) + (mins / 60.0);

    if (hemi == 'S' || hemi == 's' || hemi == 'W' || hemi == 'w') {
        res = -res;
    } else if (hemi != 'N' && hemi != 'n' && hemi != 'E' && hemi != 'e') {
        return false;
    }
    outDeg = res;
    return true;
}

void GpsQthParser::setCachedGrid(const char* grid) {
    if (!grid || strlen(grid) < 4 || grid[0] == '-') return;
    size_t len = strlen(grid);
    if (len > 6) len = 6;
    for (size_t i = 0; i < len; ++i) {
        char c = grid[i];
        if (i < 2) {
            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        } else if (i >= 4) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        status_.grid[i] = c;
    }
    status_.grid[len] = '\0';
    status_.hasGrid = true;
}

void GpsQthParser::setOverride(bool enabled, const char* manualGrid) {
    status_.overrideActive = enabled;
    if (manualGrid && manualGrid[0] != '\0') {
        setCachedGrid(manualGrid);
    }
    if (enabled) {
        status_.hasFix = false;
    }
}

void GpsQthParser::setGridLength(uint8_t len) {
    status_.gridLength = (len == 4) ? 4 : 6;
}

void GpsQthParser::feedChar(char c) {
    if (c == '$') {
        inSentence_ = true;
        lineLen_    = 0;
        lineBuf_[lineLen_++] = c;
        return;
    }
    if (!inSentence_) return;

    if (c == '\r' || c == '\n') {
        if (lineLen_ > 6) {
            lineBuf_[lineLen_] = '\0';
            processSentence(lineBuf_);
        }
        inSentence_ = false;
        lineLen_    = 0;
        return;
    }

    if (lineLen_ + 1 < sizeof(lineBuf_)) {
        lineBuf_[lineLen_++] = c;
    } else {
        inSentence_ = false;
        lineLen_    = 0;
    }
}

void GpsQthParser::feedString(const char* s) {
    if (!s) return;
    while (*s) {
        feedChar(*s++);
    }
}

void GpsQthParser::processSentence(const char* line) {
    if (!verifyChecksum(line)) return;

    status_.sentencesRx++;

    // Make a mutable copy up to '*' and split on ','
    char work[128];
    const char* star = strchr(line, '*');
    size_t copyLen = star ? static_cast<size_t>(star - line) : strlen(line);
    if (copyLen >= sizeof(work)) copyLen = sizeof(work) - 1;
    memcpy(work, line, copyLen);
    work[copyLen] = '\0';

    const char* fields[20];
    int count = 0;
    char* p = work;
    fields[count++] = p;
    while (*p && count < 20) {
        if (*p == ',') {
            *p = '\0';
            fields[count++] = p + 1;
        }
        p++;
    }

    if (count < 6 || strlen(fields[0]) < 6) return;
    const char* type = fields[0] + 3;  // Skip "$GP" / "$GN" / "$GL" / "$GA"

    if (strcmp(type, "RMC") == 0) {
        parseRmc(fields, count);
    } else if (strcmp(type, "GGA") == 0) {
        parseGga(fields, count);
    }
}

void GpsQthParser::parseRmc(const char* fields[], int count) {
    // $GxRMC,hhmmss.ss,A/V,lat,N/S,lon,E/W,sog,cog,ddmmyy,...
    if (count < 10) return;

    // UTC time (HHMMSS)
    if (strlen(fields[1]) >= 6) {
        memcpy(status_.utcTime, fields[1], 6);
        status_.utcTime[6] = '\0';
        status_.hasTime = true;
    }

    // UTC date (DDMMYY -> YYYYMMDD)
    if (strlen(fields[9]) >= 6) {
        char dd[3] = {fields[9][0], fields[9][1], '\0'};
        char mm[3] = {fields[9][2], fields[9][3], '\0'};
        char yy[3] = {fields[9][4], fields[9][5], '\0'};
        snprintf(status_.utcDate, sizeof(status_.utcDate), "20%s%s%s", yy, mm, dd);
    }

    if (!status_.overrideActive && fields[2][0] == 'A') {
        double lat = 0.0, lon = 0.0;
        if (parseNmeaCoord(fields[3], fields[4][0], lat) &&
            parseNmeaCoord(fields[5], fields[6][0], lon)) {
            status_.latitude  = lat;
            status_.longitude = lon;
            status_.hasFix    = true;
            status_.hasGrid   = true;
            latLonToMaidenhead(lat, lon, status_.grid);
        }
    }
}

void GpsQthParser::parseGga(const char* fields[], int count) {
    // $GxGGA,hhmmss.ss,lat,N/S,lon,E/W,fixQ,numSats,...
    if (count < 8) return;

    if (strlen(fields[1]) >= 6) {
        memcpy(status_.utcTime, fields[1], 6);
        status_.utcTime[6] = '\0';
        status_.hasTime = true;
    }

    int fixQ = atoi(fields[6]);
    status_.satellites = static_cast<uint8_t>(atoi(fields[7]));
    if (count > 8 && fields[8][0] != '\0') {
        status_.hdop = static_cast<float>(atof(fields[8]));
    }
    if (count > 9 && fields[9][0] != '\0') {
        status_.altitudeM = static_cast<float>(atof(fields[9]));
    }

    if (!status_.overrideActive && fixQ > 0) {
        double lat = 0.0, lon = 0.0;
        if (parseNmeaCoord(fields[2], fields[3][0], lat) &&
            parseNmeaCoord(fields[4], fields[5][0], lon)) {
            status_.latitude  = lat;
            status_.longitude = lon;
            status_.hasFix    = true;
            status_.hasGrid   = true;
            latLonToMaidenhead(lat, lon, status_.grid);
        }
    } else if (!status_.overrideActive) {
        status_.hasFix = false;
    }
}

}  // namespace cw
