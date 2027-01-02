#include "../win32/ui_win32.h"
#include "../resources/loading.h"
#include "shaders/clear_dxbc.h"
#include "shaders/cover_dxbc.h"
#include "shaders/halve_dxbc.h"
#include "shaders/soften_dxbc.h"
#include <algorithm>

// d3d11 side of mira::effects: every effect is a pixel shader that the draw list callback swaps in, everything else stays as
// the renderer set it (except for those reading the backdrop, which don't blend)

static std::vector<mira::t_loading<ID3D11PixelShader*>> shaders; // by t_shader::index, made while the app starts. some drivers take long for one they don't know yet
static ID3D11Buffer* constant_buffer = nullptr;
static ID3D11Buffer* batch_buffer = nullptr;       // for the effects drawn along with everything else, see effects::batch
static ID3D11VertexShader* cover = nullptr;
static ID3D11PixelShader* halve = nullptr;
static ID3D11PixelShader* soften = nullptr;
static ID3D11PixelShader* nothing = nullptr;

// of the window that's being worked with
static ID3D11Texture2D* backdrop = nullptr;           // copy of the frame the blur reads from
static ID3D11ShaderResourceView* backdrop_view = nullptr;
static bool backdrop_wanted = false; // by an effect, an app without glass doesn't pay for it
namespace {
    struct t_level { // of the backdrop, the blur draws into the smaller ones. see core::drawing::passes()
        ID3D11ShaderResourceView* view = nullptr;
        ID3D11RenderTargetView* target = nullptr;
        int width = 0, height = 0;
    };
}
static std::vector<t_level> levels;
static ID3D11Texture2D* before = nullptr; // see platform::keep_frame()
static ID3D11ShaderResourceView* before_view = nullptr;

static void destroy_backdrop() {
    for (t_level& level : levels) {
        mira_win32::release(level.view);
        mira_win32::release(level.target);
    }
    levels.clear();
    mira::core::changes::lost.clear(); // everything that was in it
    mira_win32::release(backdrop_view);
    mira_win32::release(backdrop);
}

void mira_win32::effect_renderer::destroy_window() {
    destroy_backdrop();
    mira::platform::free_kept_frame();
}

static ID3D11PixelShader* make_shader(const void* code, size_t size) {
    ID3D11PixelShader* made = nullptr;
    mira_win32::d3d::device->CreatePixelShader(code, size, nullptr, &made);
    return made;
}

bool mira_win32::effect_renderer::create() {
    for (const mira::effects::t_shader* shader : mira::effects::all())
        shaders.emplace_back([shader] { return make_shader(shader->code, shader->size); });
    if (FAILED(d3d::device->CreateVertexShader(cover_dxbc, sizeof(cover_dxbc), nullptr, &cover)) ||
        FAILED(d3d::device->CreatePixelShader(halve_dxbc, sizeof(halve_dxbc), nullptr, &halve)) ||
        FAILED(d3d::device->CreatePixelShader(soften_dxbc, sizeof(soften_dxbc), nullptr, &soften)) ||
        FAILED(d3d::device->CreatePixelShader(clear_dxbc, sizeof(clear_dxbc), nullptr, &nothing)))
        return false;

    constant_buffer = renderer::create_constants(mira::effects::t_fill::max_floats * sizeof(float));
    batch_buffer = renderer::create_constants(mira::effects::max_batched * sizeof(mira::effects::t_batched));
    return constant_buffer && batch_buffer;
}

void mira_win32::effect_renderer::update_backdrop() { // without it the blur draws a plain panel, see backdrop_texture()
    if (!d3d::canvas || !backdrop_wanted)
        return;
    D3D11_TEXTURE2D_DESC desc;
    d3d::canvas->GetDesc(&desc);
    if (backdrop) {
        D3D11_TEXTURE2D_DESC current;
        backdrop->GetDesc(&current);
        if (current.Width == desc.Width && current.Height == desc.Height && current.Format == desc.Format)
            return;
        destroy_backdrop();
    }

    desc.MipLevels = (UINT)mira::effects::backdrop_levels((int)desc.Width, (int)desc.Height);
    desc.ArraySize = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    desc.CPUAccessFlags = 0;
    desc.MiscFlags = 0;
    if (FAILED(d3d::device->CreateTexture2D(&desc, nullptr, &backdrop)))
        return;
    if (FAILED(d3d::device->CreateShaderResourceView(backdrop, nullptr, &backdrop_view))) {
        destroy_backdrop();
        return;
    }
    levels.resize(desc.MipLevels);
    for (UINT i = 0; i < desc.MipLevels; i++) {
        t_level& level = levels[i];
        level.width = (int)(desc.Width >> i);
        level.height = (int)(desc.Height >> i);
        D3D11_SHADER_RESOURCE_VIEW_DESC view = {};
        view.Format = desc.Format;
        view.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        view.Texture2D.MostDetailedMip = i;
        view.Texture2D.MipLevels = 1;
        D3D11_RENDER_TARGET_VIEW_DESC target = {};
        target.Format = desc.Format;
        target.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
        target.Texture2D.MipSlice = i;
        if (FAILED(d3d::device->CreateShaderResourceView(backdrop, &view, &level.view)) || FAILED(d3d::device->CreateRenderTargetView(backdrop, &target, &level.target))) {
            destroy_backdrop();
            return;
        }
    }
}

void mira_win32::effect_renderer::destroy() {
    for (mira::t_loading<ID3D11PixelShader*>& shader : shaders)
        shader.stop(); // no thread should begin with another one while the first ones are waited for
    for (mira::t_loading<ID3D11PixelShader*>& shader : shaders)
        if (shader.get()) shader.get()->Release();
    shaders.clear();
    release(constant_buffer);
    release(batch_buffer);
    release(cover);
    release(halve);
    release(soften);
    release(nothing);
    if (memories)
        memories->destroy();
}

void mira_win32::effect_renderer::upload_batch() {
    using mira::effects::batch;
    if (void* const to = batch.empty() ? nullptr : renderer::begin_writing(batch_buffer)) {
        memcpy(to, batch.data(), batch.size() * sizeof(batch[0]));
        d3d::device_context->Unmap(batch_buffer, 0);
    }
    d3d::device_context->PSSetConstantBuffers(1, 1, &batch_buffer); // nothing else uses 1, it stays
}

static D3D11_RECT to_d3d(const t_rect& rect) { return { (LONG)rect.min.x, (LONG)rect.min.y, (LONG)rect.max.x, (LONG)rect.max.y }; }

static void cover_parts(const mira::core::changes::t_region& parts, t_vec2 size, ID3D11PixelShader* shader) { // of a target that big. cover.hlsl is set
    ID3D11DeviceContext* context = mira_win32::d3d::device_context;
    mira_win32::renderer::set_viewport(size);
    context->PSSetShader(shader, nullptr, 0);
    for (int i = 0; i < parts.count; i++) {
        const D3D11_RECT part = to_d3d(parts.rects[i]);
        context->RSSetScissorRects(1, &part);
        context->Draw(3, 0);
    }
}

void mira_win32::effect_renderer::clear(const mira::core::changes::t_region& parts) {
    renderer::cover_begins();
    d3d::device_context->VSSetShader(cover, nullptr, 0);
    cover_parts(parts, parts.bounds().max, nothing);
}

static void copy_frame(const mira::core::drawing::t_copy& copy) { // what's been drawn so far, for the blur to read
    for (int i = 0; i < copy.parts.count; i++) {
        const D3D11_RECT part = to_d3d(copy.parts.rects[i]);
        const D3D11_BOX box = { (UINT)part.left, (UINT)part.top, 0, (UINT)part.right, (UINT)part.bottom, 1 };
        mira_win32::d3d::device_context->CopySubresourceRegion(backdrop, 0, box.left, box.top, 0, mira_win32::d3d::canvas, 0, &box);
    }
    mira::platform::frame_stats.copied_pixels += (int)copy.parts.pixels();
}

static void upload_constants(const mira::effects::t_command& effect, int first) {
    ID3D11DeviceContext* context = mira_win32::d3d::device_context;
    if (void* const to = mira_win32::renderer::begin_writing(constant_buffer)) {
        memcpy(to, &mira::effects::constants[first], effect.floats * sizeof(float));
        context->Unmap(constant_buffer, 0);
    }
    context->PSSetConstantBuffers(0, 1, &constant_buffer);
}
static void upload_constants(const mira::effects::t_command& effect) { upload_constants(effect, effect.first); }

static void blur_backdrop(const mira::core::drawing::t_copy& copy) { // after it, into the smaller levels
    mira::core::drawing::t_pass passes[4];
    const int count = levels.empty() ? 0 : mira::core::drawing::passes(copy, levels[0].width, levels[0].height, passes);
    if (count == 0)
        return;
    ID3D11DeviceContext* context = mira_win32::d3d::device_context;
    mira_win32::renderer::cover_begins();
    context->VSSetShader(cover, nullptr, 0);
    upload_constants(mira::effects::commands[copy.soften]);
    for (int i = 0; i < count; i++) {
        const mira::core::drawing::t_pass& pass = passes[i];
        const t_level& level = levels[pass.level];
        ID3D11ShaderResourceView* none[1 + mira::effects::max_textures] = {};
        context->PSSetShaderResources(0, (UINT)std::size(none), none); // one may still be the level that's drawn into now
        context->OMSetRenderTargets(1, &level.target, nullptr);
        context->PSSetShaderResources(0, 1, &levels[pass.level - 1].view);
        cover_parts(pass.parts, t_vec2((float)level.width, (float)level.height), pass.soften ? soften : halve);
    }

    mira_win32::renderer::vertices_begin();
}

static ID3D11PixelShader* get(const mira::effects::t_shader& shader) { // null when it couldn't be made, it doesn't show then
    ID3D11PixelShader* const out = shaders[shader.index].get();
    if (!out)
        mira_win32::d3d::look_for_loss();
    return out;
}

void mira_win32::effect_renderer::draw_steps(int command) {
    using namespace mira::effects;
    renderer::cover_begins();
    d3d::device_context->VSSetShader(cover, nullptr, 0);
    for (const t_step& step : steps) {
        const t_command& effect = commands[step.command];
        if (command < 0 ? (effect.shader->uses & uses_backdrop) != 0 : step.command != command)
            continue;
        upload_constants(effect, step.first);
        memories->draw(step, get(*effect.shader));
    }
}

static void bind(const mira::effects::t_command& effect, int index) {
    ID3D11DeviceContext* context = mira_win32::d3d::device_context;
    if (effect.shader->uses & mira::effects::uses_backdrop) {
        if (effect.copy >= 0) {
            const mira::core::drawing::t_copy& copy = mira::core::drawing::copies[effect.copy];
            copy_frame(copy);
            blur_backdrop(copy);
        }
        if (effect.memory && std::any_of(mira::effects::steps.begin(), mira::effects::steps.end(), [index](const mira::effects::t_step& step) { return step.command == index; })) {
            mira_win32::effect_renderer::draw_steps(index);
            mira_win32::renderer::vertices_begin();
        }
        mira_win32::renderer::blend(false); // the blur works out the final pixel itself, see blur.hlsl
    }
    ID3D11ShaderResourceView* textures[mira::effects::max_textures] = {};
    for (int i = 0; i < mira::effects::max_textures; i++)
        if (effect.textures[i])
            textures[i] = *(ID3D11ShaderResourceView**)effect.textures[i];
    context->PSSetShaderResources(1, mira::effects::max_textures, textures);
    upload_constants(effect);
    context->PSSetShader(get(*effect.shader), nullptr, 0);
}

bool mira::platform::replace_shader(const effects::t_shader& shader, const void* code, size_t size, std::string*) {
    ID3D11PixelShader* const made = (size_t)shader.index < shaders.size() ? make_shader(code, size) : nullptr;
    if (!made)
        return false;
    ID3D11PixelShader*& old = shaders[shader.index].get();
    if (old)
        old->Release();
    old = made;
    return true;
}

void mira::platform::draw_effect(const t_drawlist*, const t_draw* command) {
    const int index = (int)(intptr_t)command->data;
    bind(effects::commands[index], index);
}

t_texture mira::platform::backdrop_texture() {
    if (!backdrop_wanted) {
        backdrop_wanted = true;
        mira_win32::effect_renderer::update_backdrop();
    }
    return backdrop_view ? &backdrop_view : nullptr;
}

void mira::platform::free_kept_frame() {
    mira_win32::release(before_view);
    mira_win32::release(before);
}

bool mira::platform::keep_frame() {
    using namespace mira_win32;
    free_kept_frame();
    if (!d3d::canvas || d3d::blank || device_lost)
        return false;
    D3D11_TEXTURE2D_DESC desc;
    d3d::canvas->GetDesc(&desc);
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(d3d::device->CreateTexture2D(&desc, nullptr, &before)) || FAILED(d3d::device->CreateShaderResourceView(before, nullptr, &before_view))) {
        free_kept_frame();
        return false;
    }
    d3d::device_context->CopyResource(before, d3d::canvas); // it has the last frame until the next one is drawn
    return true;
}

t_texture mira::platform::kept_frame() { return before_view ? &before_view : nullptr; }

static const mira::ui::t_kept kept(mira::ui::of_window, backdrop, backdrop_view, backdrop_wanted, levels, before, before_view);
