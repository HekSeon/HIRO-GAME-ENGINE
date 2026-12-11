#include "BasicShaders.h"
#include "BasicShaderSource.h"
#include "Core/Log.h"

namespace Hiro
{
namespace
{
template<size_t Size>
bool Compile(const char (&source)[Size], const char* filename, const char* profile,
    Microsoft::WRL::ComPtr<ID3DBlob>& shader)
{
    Microsoft::WRL::ComPtr<ID3DBlob> diagnostics;
    const HRESULT result = D3DCompile(source, Size - 1, filename, nullptr, nullptr, "Main", profile,
        D3DCOMPILE_ENABLE_STRICTNESS, 0, &shader, &diagnostics);
    if (FAILED(result) && diagnostics)
        LogError(static_cast<const char*>(diagnostics->GetBufferPointer()));
    return CheckHResult(filename, result);
}
}

bool CompileBasicShaders(Microsoft::WRL::ComPtr<ID3DBlob>& vertex,
    Microsoft::WRL::ComPtr<ID3DBlob>& pixel)
{
    return Compile(BasicVertexShaderSource, "basic_vs.hlsl", "vs_5_0", vertex) &&
        Compile(BasicPixelShaderSource, "basic_ps.hlsl", "ps_5_0", pixel);
}
}
