// SPDX-License-Identifier: GPL-3.0-only
#pragma once

enum class ParamKind { Int, Bipolar, Bool, Choice };

struct ParamInfo
{
    int engineIndex;            // firmware parameter number (PAR_*)
    const char* id;             // stable plugin parameter id suffix
    const char* name;           // display name
    const char* group;          // voice tab
    const char* section;        // section within the tab
    int minValue, maxValue;     // engine value range
    int defaultValue;           // init kit value
    ParamKind kind;
    const char* const* choices; // indexed by engine value (Choice)
    int displayOffset;          // Bipolar: shown value = engine value - offset
};
