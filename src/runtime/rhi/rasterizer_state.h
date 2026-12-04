#pragma once

#include <string>
#include "core/types.h"
#include "formats.h"
#include "rhi/resource.h"

namespace gr::rhi
{

enum class CULL_MODE
{
    CULL_MODE_NONE = 0,
    CULL_MODE_FRONT,
    CULL_MODE_BACK,
};

enum class FILL_MODE
{
    FILL_MODE_WIREFRAME = 0,
    FILL_MODE_SOLID,
};

enum class DEPTH_COMPARISON_FUNC
{
    COMPARISON_NONE = 0,
    COMPARISON_FUNC_NEVER = 1,
    COMPARISON_FUNC_LESS = 2,
    COMPARISON_FUNC_EQUAL = 3,
    COMPARISON_FUNC_LESS_EQUAL = 4,
    COMPARISON_FUNC_GREATER = 5,
    COMPARISON_FUNC_NOT_EQUAL = 6,
    COMPARISON_FUNC_GREATER_EQUAL = 7,
    COMPARISON_FUNC_ALWAYS = 8
};

enum class GrDepthWriteMask
{
    WriteZero = 0,
    WriteAll = 1
};

enum class PrimitiveTopology
{
    PointList,
    LineList,
    LineStrip,
    TriangleList,
    TriangleStrip,
};

// TODO remove/rename to DepthStencilState
struct DepthStencilDesc
{
    bool                    depthEnable;
    GrDepthWriteMask        depthWriteMask;
    DEPTH_COMPARISON_FUNC   depthFunc;
    bool                    stencilEnable;
    U8                      stencilReadMask;
    U8                      stencilWriteMask;

    // TODO StencilOp Desc
    // most likely never gonna be used by CPU case,
    // but reminder that those fields are missing
};

struct DepthStencilState
{
    bool                    depthEnable;
    GrDepthWriteMask        depthWriteMask;
    GrComparisonFunc        depthFunc;
    bool                    stencilEnable;
    U8                      stencilReadMask;
    U8                      stencilWriteMask;
};

enum class InputClass
{
    PER_VERTEX   = 0,
    PER_INSTANCE = 1,
};

enum class InputType
{
    BINORMAL,        // float4
    BLENDINDICES,    // uint
    BLENDWEIGHT,     // float
    COLOR,           // float4
    NORMAL,          // float4
    POSITION,        // float4
    POSITIONT,       // float4 (transformed)
    PSIZE,           // float
    TANGENT,         // float4
    TEXCOORD,        // float4
    COUNT
};

inline const char* InputTypeToString(InputType type)
{
    switch (type)
    {
    case InputType::BINORMAL:        return "BINORMAL";
    case InputType::BLENDINDICES:    return "BLENDINDICES";
    case InputType::BLENDWEIGHT:     return "BLENDWEIGHT";
    case InputType::COLOR:           return "COLOR";
    case InputType::NORMAL:          return "NORMAL";
    case InputType::POSITION:        return "POSITION";
    case InputType::POSITIONT:       return "POSITIONT";
    case InputType::PSIZE:           return "PSIZE";
    case InputType::TANGENT:         return "TANGENT";
    case InputType::TEXCOORD:        return "TEXCOORD";
    case InputType::COUNT:           return "COUNT";
    }

    return "";
}

struct InputLayoutState
{
    InputType   eInputType;
    U32         semanticIndex;
    GrFormat    format;
    U32         inputSlot;
    U32         alignedByteOffset;
    InputClass  inputSlotClass;
    U32         instanceDataStepRate;
};

struct RasterizerState
{
    FILL_MODE   fillMode = FILL_MODE::FILL_MODE_SOLID;
    CULL_MODE   cullMode = CULL_MODE::CULL_MODE_BACK;
    bool        frontCounterClockwise = true;
    int         depthBias = 0;
    float       depthBiasClamp = 0.f;
    float       slopeScaledDepthBias = 0.f;
    bool        depthClipEnable = true;
};

} // namespace gr::rhi
