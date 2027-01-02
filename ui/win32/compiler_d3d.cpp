#include "../effects/compiler.h"
#include <windows.h>
#include <d3dcompiler.h>

// for effects::rewrite(): windows has the compiler that fxc is made of. only in apps with miraui_add_shader_compiler()

using namespace mira;

namespace {
    class t_includer final : public ID3DInclude {
    public:
        t_includer(const std::string& file, const std::string& code) : files(file, code) {}
        HRESULT __stdcall Open(D3D_INCLUDE_TYPE, LPCSTR name, LPCVOID, LPCVOID* data, UINT* size) override {
            std::string_view text;
            if (!files.find(name, &text))
                return E_FAIL;
            *data = text.data();
            *size = (UINT)text.size();
            return S_OK;
        }
        HRESULT __stdcall Close(LPCVOID) override { return S_OK; }
    private:
        effects::t_included files;
    };
}

bool mira::effects::compile_shader(const std::string& main, const std::string& file, const std::string& code, std::vector<char>* out, std::string* printed) {
    static const pD3DCompile compile = [] {
        const HMODULE library = LoadLibraryExW(L"d3dcompiler_47.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        return library ? (pD3DCompile)(void*)GetProcAddress(library, "D3DCompile") : nullptr;
    }();
    if (!compile) {
        *printed = "windows has no d3dcompiler_47.dll";
        return false;
    }
    t_includer includer(file, code);
    ID3DBlob* made = nullptr, * messages = nullptr;
    const HRESULT result = compile(main.data(), main.size(), "generated", nullptr, &includer, "main", "ps_4_0", 0, 0, &made, &messages);
    if (SUCCEEDED(result) && made)
        out->assign((const char*)made->GetBufferPointer(), (const char*)made->GetBufferPointer() + made->GetBufferSize());
    else if (messages)
        printed->assign((const char*)messages->GetBufferPointer(), messages->GetBufferSize());
    for (ID3DBlob* const blob : { made, messages })
        if (blob)
            blob->Release();
    return SUCCEEDED(result);
}
