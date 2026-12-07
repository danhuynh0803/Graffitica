#pragma once

#include <stdexcept>
#include <wrl/wrappers/corewrappers.h>
#include <string>
#include "rhi/rhi_enums.h"
#include "rhi/rasterizer_state.h"

// Assign a name to the object to aid with debugging.
#if defined(_DEBUG) || defined(DBG)
inline void SetName(ID3D12Object* pObject, LPCWSTR name)
{
    pObject->SetName(name);
}
inline void SetNameIndexed(ID3D12Object* pObject, LPCWSTR name, UINT index)
{
    WCHAR fullName[50];
    if (swprintf_s(fullName, L"%s[%u]", name, index) > 0)
    {
        pObject->SetName(fullName);
    }
}
#else
inline void SetName(ID3D12Object*, LPCWSTR)
{
}
inline void SetNameIndexed(ID3D12Object*, LPCWSTR, UINT)
{
}
#endif

// Naming helper for ComPtr<T>.
// Assigns the name of the variable as the name of the object.
// The indexed variant will include the index in the name of the object.
#define NAME_D3D12_OBJECT(x) SetName((x).Get(), L#x)
#define NAME_D3D12_OBJECT_INDEXED(x, n) SetNameIndexed((x)[n].Get(), L#x, n)

namespace gr::rhi
{

inline D3D12_DEPTH_WRITE_MASK ToD3D12DepthWriteMask(GrDepthWriteMask mask)
{
    switch (mask)
    {
    case GrDepthWriteMask::WriteZero:
        return D3D12_DEPTH_WRITE_MASK_ZERO;
    case GrDepthWriteMask::WriteAll:
        return D3D12_DEPTH_WRITE_MASK_ALL;
    default:
        return D3D12_DEPTH_WRITE_MASK_ALL; // fallback
    }
}

static const D3D12_COMPARISON_FUNC kComparisonLUT[] =
{
    D3D12_COMPARISON_FUNC_NEVER,
    D3D12_COMPARISON_FUNC_LESS,
    D3D12_COMPARISON_FUNC_EQUAL,
    D3D12_COMPARISON_FUNC_LESS_EQUAL,
    D3D12_COMPARISON_FUNC_GREATER,
    D3D12_COMPARISON_FUNC_NOT_EQUAL,
    D3D12_COMPARISON_FUNC_GREATER_EQUAL,
    D3D12_COMPARISON_FUNC_ALWAYS
};

inline D3D12_COMPARISON_FUNC ToD3D12ComparisonFunc(GrComparisonFunc func)
{
    return kComparisonLUT[static_cast<uint8_t>(func)];
}

//inline D3D12_COMPARISON_FUNC ToD3D12ComparisonFunc(GrComparisonFunc func)
//{
//    switch (func)
//    {
//    case GrComparisonFunc::NEVER:
//        return D3D12_COMPARISON_FUNC_NEVER;
//    case GrComparisonFunc::LESS:
//        return D3D12_COMPARISON_FUNC_LESS;
//    case GrComparisonFunc::EQUAL:
//        return D3D12_COMPARISON_FUNC_EQUAL;
//    case GrComparisonFunc::LESS_EQUAL:
//        return D3D12_COMPARISON_FUNC_LESS_EQUAL;
//    case GrComparisonFunc::GREATER:
//        return D3D12_COMPARISON_FUNC_GREATER;
//    case GrComparisonFunc::NOT_EQUAL:
//        return D3D12_COMPARISON_FUNC_NOT_EQUAL;
//    case GrComparisonFunc::GREATER_EQUAL:
//        return D3D12_COMPARISON_FUNC_GREATER_EQUAL;
//    case GrComparisonFunc::ALWAYS:
//        return D3D12_COMPARISON_FUNC_ALWAYS;
//    default:
//        return D3D12_COMPARISON_FUNC_ALWAYS; // safe fallback
//    }
//}

inline D3D12_DESCRIPTOR_HEAP_TYPE ToD3D12DescriptorHeapType(DescriptorResourceType eType)
    {
        switch (eType)
        {
        case DescriptorResourceType::ConstantBuffer:
        case DescriptorResourceType::ShaderResource:
        case DescriptorResourceType::UnorderedAccess:
            return D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        case DescriptorResourceType::Sampler:
            return D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER;
        case DescriptorResourceType::RenderTarget:
            return D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        case DescriptorResourceType::DepthStencil:
            return D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
        default:
            return D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        }
    }

inline D3D12_RESOURCE_STATES ToD3D12ResourceState(ResourceState state)
{
    switch (state)
    {
    case ResourceState::VertexBuffer:
        return D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER;

    case ResourceState::ConstantBuffer:
        return D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER;

    case ResourceState::IndexBuffer:
        return D3D12_RESOURCE_STATE_INDEX_BUFFER;

    case ResourceState::RenderTarget:
        return D3D12_RESOURCE_STATE_RENDER_TARGET;

    case ResourceState::UnorderedAccess:
        return D3D12_RESOURCE_STATE_UNORDERED_ACCESS;

    case ResourceState::DepthWrite:
        return D3D12_RESOURCE_STATE_DEPTH_WRITE;

    case ResourceState::DepthRead:
        return D3D12_RESOURCE_STATE_DEPTH_READ;

    case ResourceState::CopyDest:
        return D3D12_RESOURCE_STATE_COPY_DEST;

    case ResourceState::CopySource:
        return D3D12_RESOURCE_STATE_COPY_SOURCE;
    
    case ResourceState::Present:
        return D3D12_RESOURCE_STATE_PRESENT;

    case ResourceState::Common:
    default:
        // fallback — COMMON should always be valid
        return D3D12_RESOURCE_STATE_COMMON;
    }
}

// various dx12 utility functions
inline DXGI_FORMAT ToDXGIFormat(GrFormat fmt)
{
    switch (fmt)
    {
    case GrFormat::R8G8B8A8_UNORM:          return DXGI_FORMAT_R8G8B8A8_UNORM;
    case GrFormat::B8G8R8A8_UNORM:          return DXGI_FORMAT_B8G8R8A8_UNORM;
    case GrFormat::R8G8B8A8_SRGB:           return DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    case GrFormat::B8G8R8A8_SRGB:           return DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
    case GrFormat::R8_UNORM:                return DXGI_FORMAT_R8_UNORM;
    case GrFormat::R8_SNORM:                return DXGI_FORMAT_R8_SNORM;
    case GrFormat::R16_UINT:                return DXGI_FORMAT_R16_UINT;
    case GrFormat::R32_UINT:                return DXGI_FORMAT_R32_UINT;
    
    case GrFormat::R32G32_SFLOAT:           return DXGI_FORMAT_R32G32_FLOAT;

    case GrFormat::R32G32B32_UINT:          return DXGI_FORMAT_R32G32B32_UINT;
    case GrFormat::R32G32B32_SINT:          return DXGI_FORMAT_R32G32B32_SINT;
    case GrFormat::R32G32B32_SFLOAT:        return DXGI_FORMAT_R32G32B32_FLOAT;

    case GrFormat::R32G32B32A32_UINT:       return DXGI_FORMAT_R32G32B32A32_UINT;
    case GrFormat::R32G32B32A32_SINT:       return DXGI_FORMAT_R32G32B32A32_SINT;
    case GrFormat::R32G32B32A32_SFLOAT:     return DXGI_FORMAT_R32G32B32A32_FLOAT;

    case GrFormat::D32_SFLOAT:              return DXGI_FORMAT_D32_FLOAT;

    case GrFormat::UNDEFINED:
    default: {
        throw std::runtime_error("Format mapping missing");
        return DXGI_FORMAT_UNKNOWN;
    }

    }
}

inline bool IsDepthStencilFormat(DXGI_FORMAT fmt)
{
    switch (fmt)
    {
    // Pure depth formats
    case DXGI_FORMAT_D16_UNORM:
    case DXGI_FORMAT_D32_FLOAT:    
    // Depth + stencil formats
    case DXGI_FORMAT_D24_UNORM_S8_UINT:
    case DXGI_FORMAT_D32_FLOAT_S8X24_UINT:
    // Typeless versions (used for creating SRV/DSV pairs)
    case DXGI_FORMAT_R16_TYPELESS:
    case DXGI_FORMAT_R32_TYPELESS:
    case DXGI_FORMAT_R24G8_TYPELESS:
    case DXGI_FORMAT_R32G8X24_TYPELESS:
        return true;

    // Non-depthstencil format
    default:
        return false;
    }
}

inline bool IsDepthStencilFormat(GrFormat fmt)
{
    return IsDepthStencilFormat(ToDXGIFormat(fmt));
}

inline std::string HrToString(HRESULT hr)
{
    char s_str[64] = {};
    sprintf_s(s_str, "HRESULT of 0x%08X", static_cast<UINT>(hr));
    return std::string(s_str);
}

class HrException : public std::runtime_error
{
    public:
        HrException(HRESULT hr) : std::runtime_error(HrToString(hr)), m_hr(hr) {}
        HRESULT Error() const { return m_hr; }
    private:
        const HRESULT m_hr;
};

inline void ThrowIfFailed(HRESULT hr)
{
    if (FAILED(hr))
    {
        throw HrException(hr);
    }
}

inline HRESULT ReadDataFromFile(LPCWSTR filename, byte** data, UINT* size)
{
    using namespace Microsoft::WRL;

#if WINVER >= _WIN32_WINNT_WIN8
    CREATEFILE2_EXTENDED_PARAMETERS extendedParams = {};
    extendedParams.dwSize = sizeof(CREATEFILE2_EXTENDED_PARAMETERS);
    extendedParams.dwFileAttributes = FILE_ATTRIBUTE_NORMAL;
    extendedParams.dwFileFlags = FILE_FLAG_SEQUENTIAL_SCAN;
    extendedParams.dwSecurityQosFlags = SECURITY_ANONYMOUS;
    extendedParams.lpSecurityAttributes = nullptr;
    extendedParams.hTemplateFile = nullptr;

    Wrappers::FileHandle file(CreateFile2(filename, GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING, &extendedParams));
#else
    Wrappers::FileHandle file(CreateFile(filename, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN | SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS, nullptr));
#endif
    if (file.Get() == INVALID_HANDLE_VALUE)
    {
        throw std::exception();
    }

    FILE_STANDARD_INFO fileInfo = {};
    if (!GetFileInformationByHandleEx(file.Get(), FileStandardInfo, &fileInfo, sizeof(fileInfo)))
    {
        throw std::exception();
    }

    if (fileInfo.EndOfFile.HighPart != 0)
    {
        throw std::exception();
    }

    *data = reinterpret_cast<byte*>(malloc(fileInfo.EndOfFile.LowPart));
    *size = fileInfo.EndOfFile.LowPart;

    if (!ReadFile(file.Get(), *data, fileInfo.EndOfFile.LowPart, nullptr, nullptr))
    {
        throw std::exception();
    }

    return S_OK;
}

#ifdef D3D_COMPILE_STANDARD_FILE_INCLUDE
inline Microsoft::WRL::ComPtr<ID3DBlob> CompileShader(
    const std::wstring& filename,
    const D3D_SHADER_MACRO* defines,
    const std::string& entrypoint,
    const std::string& target)
{
    UINT compileFlags = 0;
#if defined(_DEBUG) || defined(DBG)
    compileFlags = D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif

    HRESULT hr;

    Microsoft::WRL::ComPtr<ID3DBlob> byteCode = nullptr;
    Microsoft::WRL::ComPtr<ID3DBlob> errors;
    hr = D3DCompileFromFile(filename.c_str(), defines, D3D_COMPILE_STANDARD_FILE_INCLUDE,
        entrypoint.c_str(), target.c_str(), compileFlags, 0, &byteCode, &errors);

    if (errors != nullptr)
    {
        OutputDebugStringA((char*)errors->GetBufferPointer());
    }
    ThrowIfFailed(hr);

    return byteCode;
}
#endif

}
