#include "../win32/ui_win32.h"
#include <unordered_set>

// d3d11 side of effects::t_memory: two textures with four 16 bit floats for each pixel, a format every device can draw into, blend
// and read smoothly. a step that's asked if it changed anything begins with what was there, and the pixels it draws are counted

using namespace celosia_win32;

namespace {
    struct t_picture {
        ID3D11Texture2D* texture = nullptr;
        ID3D11ShaderResourceView* view = nullptr;
        ID3D11RenderTargetView* target = nullptr;
        int width = 0, height = 0;
        bool fit(int width, int height); // false when there's no memory for it
        void destroy();
    };
    struct t_pictures {
        t_picture both[2];
        int newest = 0;
        ID3D11Query* counter = nullptr; // of the pixels that changed, once it was asked
        void destroy();
    };
}
static std::unordered_set<t_pictures*>& all = *new std::unordered_set<t_pictures*>; // the last windows are closed after the device, they ask in here

bool t_picture::fit(int w, int h) {
    if (target && width == w && height == h)
        return true;
    destroy();
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = (UINT)w;
    desc.Height = (UINT)h;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(d3d::device->CreateTexture2D(&desc, nullptr, &texture)) || FAILED(d3d::device->CreateShaderResourceView(texture, nullptr, &view)) || FAILED(d3d::device->CreateRenderTargetView(texture, nullptr, &target))) {
        destroy();
        return false;
    }
    width = w;
    height = h;
    return true;
}

void t_picture::destroy() {
    release(target);
    release(view);
    release(texture);
}

void t_pictures::destroy() {
    for (t_picture& picture : both)
        picture.destroy();
    release(counter);
}

static void forget(void* pictures) {
    t_pictures* const p = (t_pictures*)pictures;
    if (all.erase(p) == 0) // it went along with the device
        return;
    p->destroy();
    delete p;
}

static void destroy() {
    for (t_pictures* const p : all) {
        p->destroy();
        delete p;
    }
    all.clear();
}

bool celosia::platform::fit_memory(effects::t_memory& memory, int width, int height) {
    if (!memory.pictures) {
        t_pictures* const made = new t_pictures;
        all.insert(made);
        memory.pictures = { made, forget };
    }
    t_pictures& p = *(t_pictures*)memory.pictures.get();
    t_picture& newest = p.both[p.newest];
    if (!newest.target) { // the first step finds nothing there
        if (!newest.fit(width, height))
            return false;
        const float nothing[4] = {};
        d3d::device_context->ClearRenderTargetView(newest.target, nothing);
    }
    memory.newest = newest.view;
    return p.both[1 - p.newest].fit(width, height);
}

int celosia::platform::memory_changes(effects::t_memory& memory) {
    const t_pictures* const p = (const t_pictures*)memory.pictures.get();
    UINT64 drawn = 0;
    if (!p || !p->counter)
        return 1;
    const HRESULT result = d3d::device_context->GetData(p->counter, &drawn, sizeof(drawn), D3D11_ASYNC_GETDATA_DONOTFLUSH);
    return result == S_FALSE ? -1 : result != S_OK || drawn > 0;
}

static void draw(const celosia::effects::t_step& step, ID3D11PixelShader* shader) {
    using namespace celosia::effects;
    ID3D11DeviceContext* const context = d3d::device_context;
    t_pictures& p = *(t_pictures*)step.memory->pictures.get();
    t_picture& newest = p.both[p.newest], & next = p.both[1 - p.newest];
    ID3D11ShaderResourceView* textures[1 + max_textures] = {};
    context->PSSetShaderResources(0, 1 + max_textures, textures); // one may still be what's drawn into now
    if (step.asks) { // it only draws what's different
        context->CopyResource(next.texture, newest.texture);
        const D3D11_QUERY_DESC desc = { D3D11_QUERY_OCCLUSION, 0 };
        if (!p.counter && FAILED(d3d::device->CreateQuery(&desc, &p.counter)))
            p.counter = nullptr;
    }
    context->OMSetRenderTargets(1, &next.target, nullptr);
    for (int i = 0; i < max_textures; i++)
        if (const t_texture texture = commands[step.command].textures[i])
            textures[1 + i] = *(ID3D11ShaderResourceView**)texture;
    context->PSSetShaderResources(0, 1 + max_textures, textures);
    context->PSSetShader(shader, nullptr, 0);
    renderer::set_viewport(t_vec2((float)step.width, (float)step.height));
    const D3D11_RECT all_of_it = { 0, 0, step.width, step.height };
    context->RSSetScissorRects(1, &all_of_it);
    const bool counts = step.asks && p.counter;
    if (counts)
        context->Begin(p.counter);
    context->Draw(3, 0);
    if (counts)
        context->End(p.counter);
    p.newest = 1 - p.newest;
    step.memory->newest = next.view;
}

void celosia::platform::start_memories() {
    static constexpr effect_renderer::t_memories functions = { ::draw, ::destroy };
    effect_renderer::memories = &functions;
}
