#include "../glfw/ui_glfw.h"
#include <unordered_set>

// vulkan side of effects::t_memory: two images with four 16 bit floats for each pixel, a format every device can draw into, blend and
// read smoothly. both can be read outside of a step. one that's asked if it changed anything begins with what was there, and the
// pixels it draws are counted

using namespace celosia_glfw;

static constexpr VkFormat format = VK_FORMAT_R16G16B16A16_SFLOAT;
static VkRenderPass over = VK_NULL_HANDLE, onto = VK_NULL_HANDLE; // all of the image is drawn, or what's there stays

namespace {
    struct t_picture {
        vulkan::t_image image;
        VkFramebuffer framebuffer = VK_NULL_HANDLE;
        VkDescriptorPool pool = VK_NULL_HANDLE;
        VkDescriptorSet set = VK_NULL_HANDLE;
        int width = 0, height = 0;
        bool create(int width, int height); // false when it only got halfway
        void destroy();
    };
    struct t_pictures {
        t_picture both[2];
        int newest = 0;
        VkQueryPool counter = VK_NULL_HANDLE; // of the pixels that changed, once it was asked
        int changes = -1;                     // what it said
        void destroy();
    };
}
static std::unordered_set<t_pictures*>& all = *new std::unordered_set<t_pictures*>; // the last windows are closed after the device, they ask in here

bool t_picture::create(int w, int h) {
    if (!image.create(w, h, format, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT))
        return false;
    VkFramebufferCreateInfo frame = { VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO };
    frame.renderPass = over;
    frame.attachmentCount = 1;
    frame.pAttachments = &image.view;
    frame.width = (uint32_t)w;
    frame.height = (uint32_t)h;
    frame.layers = 1;
    if (vkCreateFramebuffer(vulkan::device, &frame, nullptr, &framebuffer) != VK_SUCCESS) {
        framebuffer = VK_NULL_HANDLE;
        return false;
    }
    const VkDescriptorPoolSize size = { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1 };
    VkDescriptorPoolCreateInfo info = { VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };
    info.maxSets = 1;
    info.poolSizeCount = 1;
    info.pPoolSizes = &size;
    if (vkCreateDescriptorPool(vulkan::device, &info, nullptr, &pool) != VK_SUCCESS) {
        pool = VK_NULL_HANDLE;
        return false;
    }
    set = renderer::create_texture_set(pool, image.view);
    width = w;
    height = h;
    return set != VK_NULL_HANDLE;
}

void t_picture::destroy() {
    vkDestroyDescriptorPool(vulkan::device, pool, nullptr); // the set with it
    vkDestroyFramebuffer(vulkan::device, framebuffer, nullptr);
    image.destroy();
    *this = {};
}

void t_pictures::destroy() {
    for (t_picture& picture : both)
        picture.destroy();
    vkDestroyQueryPool(vulkan::device, counter, nullptr);
}

static void forget(void* pictures) { // once the frames on their way don't need it anymore
    t_pictures* const p = (t_pictures*)pictures;
    if (all.erase(p) > 0) // or it went along with the device
        vulkan::later([p] { p->destroy(); delete p; });
}

static VkRenderPass pass() {
    if (!over)
        over = renderer::create_pass(format, VK_ATTACHMENT_LOAD_OP_DONT_CARE);
    if (!onto)
        onto = renderer::create_pass(format, VK_ATTACHMENT_LOAD_OP_LOAD);
    return over && onto ? over : VK_NULL_HANDLE;
}

static void destroy() {
    for (t_pictures* const p : all) {
        p->destroy();
        delete p;
    }
    all.clear();
    vkDestroyRenderPass(vulkan::device, over, nullptr);
    vkDestroyRenderPass(vulkan::device, onto, nullptr);
    over = onto = VK_NULL_HANDLE;
}

static void change(VkCommandBuffer commands, VkImage image, VkImageLayout from, VkImageLayout to) { // what it's ready for
    const auto access = [](VkImageLayout layout, bool before) -> VkAccessFlags {
        switch (layout) {
            case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL: return VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | (before ? 0 : VK_ACCESS_COLOR_ATTACHMENT_READ_BIT);
            case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL: return VK_ACCESS_TRANSFER_WRITE_BIT;
            case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL: return before ? 0 : VK_ACCESS_TRANSFER_READ_BIT;
            case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL: return before ? 0 : VK_ACCESS_SHADER_READ_BIT;
            default: return 0;
        }
    };
    const auto stage = [](VkImageLayout layout) -> VkPipelineStageFlags {
        switch (layout) {
            case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL: return VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
            case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL: case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL: return VK_PIPELINE_STAGE_TRANSFER_BIT;
            default: return VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT; // also for one whose contents don't matter anymore, the last frame may still read them
        }
    };
    const VkImageMemoryBarrier barrier = vulkan::barrier(image, from, to, access(from, true), access(to, false));
    vkCmdPipelineBarrier(commands, stage(from), stage(to), 0, 0, nullptr, 0, nullptr, 1, &barrier);
}

static bool make_room(t_picture& picture, int width, int height, bool clear) {
    if (picture.set && picture.width == width && picture.height == height)
        return true;
    if (picture.image.image)
        vulkan::later([old = std::exchange(picture, {})]() mutable { old.destroy(); });
    const VkCommandBuffer commands = clear ? vulkan::before_frame() : VK_NULL_HANDLE;
    if ((clear && !commands) || !picture.create(width, height)) {
        picture.destroy();
        return false;
    }
    if (clear) {
        change(commands, picture.image.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        const VkClearColorValue nothing = {};
        const VkImageSubresourceRange all_of_it = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
        vkCmdClearColorImage(commands, picture.image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &nothing, 1, &all_of_it);
        change(commands, picture.image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    return true;
}

bool celosia::platform::fit_memory(effects::t_memory& memory, int width, int height) {
    if (!pass())
        return false;
    if (!memory.pictures) {
        t_pictures* const made = new t_pictures;
        all.insert(made);
        memory.pictures = { made, forget };
    }
    t_pictures& p = *(t_pictures*)memory.pictures.get();
    t_picture& newest = p.both[p.newest];
    if (!newest.set && !make_room(newest, width, height, true)) // the first step finds nothing there
        return false;
    memory.newest = newest.set;
    return make_room(p.both[1 - p.newest], width, height, false);
}

int celosia::platform::memory_changes(effects::t_memory& memory) { return memory.pictures ? ((t_pictures*)memory.pictures.get())->changes : 0; }

static void draw(const celosia::effects::t_step& step, VkPipeline pipeline, VkDescriptorSet constants, uint32_t offset) {
    using namespace celosia::effects;
    const VkCommandBuffer commands = effect_renderer::command_buffer;
    t_pictures& p = *(t_pictures*)step.memory->pictures.get();
    t_picture& newest = p.both[p.newest], & next = p.both[1 - p.newest];
    const t_rect all_of_it(0.f, 0.f, (float)step.width, (float)step.height);
    bool counts = step.asks;
    if (counts && !p.counter) {
        VkQueryPoolCreateInfo info = { VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO };
        info.queryType = VK_QUERY_TYPE_OCCLUSION;
        info.queryCount = 1;
        if (vkCreateQueryPool(vulkan::device, &info, nullptr, &p.counter) != VK_SUCCESS)
            p.counter = VK_NULL_HANDLE;
        counts = p.counter != VK_NULL_HANDLE;
    }
    if (step.asks) { // it only draws what's different
        change(commands, newest.image.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        change(commands, next.image.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        const VkImageCopy copy = vulkan::to_copy(all_of_it);
        vkCmdCopyImage(commands, newest.image.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, next.image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
        change(commands, newest.image.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        change(commands, next.image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    }
    else
        change(commands, next.image.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    if (counts)
        vkCmdResetQueryPool(commands, p.counter, 0, 1);

    VkRenderPassBeginInfo begin = { VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO };
    begin.renderPass = step.asks ? onto : over;
    begin.framebuffer = next.framebuffer;
    begin.renderArea = vulkan::to_vulkan(all_of_it);
    vkCmdBeginRenderPass(commands, &begin, VK_SUBPASS_CONTENTS_INLINE);
    renderer::set_viewport(commands, (uint32_t)step.width, (uint32_t)step.height);
    vkCmdSetScissor(commands, 0, 1, &begin.renderArea);
    vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
    VkDescriptorSet sets[2 + max_textures] = { newest.set, constants }; // the first is the draw's own, a step doesn't look at it
    uint32_t count = 2;
    for (const t_texture texture : celosia::effects::commands[step.command].textures)
        if (texture)
            sets[count++] = *(const VkDescriptorSet*)texture;
    vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, renderer::layout, 0, count, sets, 1, &offset);
    if (counts)
        vkCmdBeginQuery(commands, p.counter, 0, 0);
    vkCmdDraw(commands, 3, 1, 0, 0);
    if (counts)
        vkCmdEndQuery(commands, p.counter, 0);
    vkCmdEndRenderPass(commands);
    change(commands, next.image.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    p.newest = 1 - p.newest;
    step.memory->newest = next.set;
    if (step.asks)
        p.changes = counts ? -1 : 1;
    if (counts)
        vulkan::later([&p] { // it's there until then, it's only destroyed after that
            uint64_t drawn = 1;
            vkGetQueryPoolResults(vulkan::device, p.counter, 0, 1, sizeof(drawn), &drawn, sizeof(drawn), VK_QUERY_RESULT_64_BIT);
            p.changes = drawn > 0;
        });
}

void celosia::platform::start_memories() {
    static constexpr effect_renderer::t_memories functions = { ::pass, ::draw, ::destroy };
    effect_renderer::memories = &functions;
}
