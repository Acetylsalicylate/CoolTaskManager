#define _POSIX_C_SOURCE 200809L

// Build against the pinned GLFW source to get its xdg_toplevel and wl_shm objects.
#include "internal.h"

#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "wayland-client-protocol.h"
#include "xdg-shell-client-protocol.h"
#include "xdg-toplevel-icon-client.h"
#include "xdg-toplevel-icon-code.h"

static void iconSize(void* data, struct xdg_toplevel_icon_manager_v1* manager, int32_t size)
{
    (void) data;
    (void) manager;
    (void) size;
}

static void iconSizesDone(void* data, struct xdg_toplevel_icon_manager_v1* manager)
{
    (void) data;
    (void) manager;
}

static const struct xdg_toplevel_icon_manager_v1_listener iconListener = {iconSize, iconSizesDone};

static void registryGlobal(void* data, struct wl_registry* registry, uint32_t name,
                           const char* interface, uint32_t version)
{
    struct xdg_toplevel_icon_manager_v1** manager = data;
    if (!*manager && version >= 1 && strcmp(interface, xdg_toplevel_icon_manager_v1_interface.name) == 0)
    {
        *manager = wl_registry_bind(registry, name, &xdg_toplevel_icon_manager_v1_interface, 1);
        if (*manager)
            xdg_toplevel_icon_manager_v1_add_listener(*manager, &iconListener, NULL);
    }
}

static void registryGlobalRemove(void* data, struct wl_registry* registry, uint32_t name)
{
    (void) data;
    (void) registry;
    (void) name;
}

static const struct wl_registry_listener registryListener = {registryGlobal, registryGlobalRemove};

static struct wl_buffer* createIconBuffer(const GLFWimage* image)
{
    const int stride = image->width * 4;
    const int size = stride * image->height;
    FILE* file = tmpfile();
    if (!file)
        return NULL;

    const int fd = fileno(file);
    if (ftruncate(fd, size) != 0)
    {
        fclose(file);
        return NULL;
    }

    uint32_t* pixels = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (pixels == MAP_FAILED)
    {
        fclose(file);
        return NULL;
    }

    for (int i = 0; i < image->width * image->height; ++i)
    {
        const unsigned char* rgba = image->pixels + i * 4;
        const uint32_t alpha = rgba[3];
        pixels[i] = (alpha << 24) | ((rgba[0] * alpha / 255) << 16) |
                    ((rgba[1] * alpha / 255) << 8) | (rgba[2] * alpha / 255);
    }
    munmap(pixels, size);

    struct wl_shm_pool* pool = wl_shm_create_pool(_glfw.wl.shm, fd, size);
    fclose(file);
    if (!pool)
        return NULL;

    struct wl_buffer* buffer = wl_shm_pool_create_buffer(pool, 0, image->width, image->height, stride,
                                                        WL_SHM_FORMAT_ARGB8888);
    wl_shm_pool_destroy(pool);
    return buffer;
}

GLFWAPI void ctmSetWaylandIcon(GLFWwindow* handle, const GLFWimage* image)
{
    _GLFWwindow* window = (_GLFWwindow*) handle;
    struct xdg_toplevel* toplevel = window->wl.xdg.toplevel;
    if (!toplevel && window->wl.libdecor.frame && libdecor_frame_get_xdg_toplevel)
        toplevel = libdecor_frame_get_xdg_toplevel(window->wl.libdecor.frame);

    if (!toplevel || !_glfw.wl.shm || image->width != image->height)
        return;

    struct xdg_toplevel_icon_manager_v1* manager = NULL;
    struct wl_registry* registry = wl_display_get_registry(_glfw.wl.display);
    if (!registry)
        return;

    wl_registry_add_listener(registry, &registryListener, &manager);
    const int result = wl_display_roundtrip(_glfw.wl.display);
    wl_registry_destroy(registry);

    if (!manager)
        return;

    if (result >= 0)
    {
        struct wl_buffer* buffer = createIconBuffer(image);
        if (buffer)
        {
            struct xdg_toplevel_icon_v1* icon = xdg_toplevel_icon_manager_v1_create_icon(manager);
            if (icon)
            {
                xdg_toplevel_icon_v1_add_buffer(icon, buffer, 1);
                xdg_toplevel_icon_manager_v1_set_icon(manager, toplevel, icon);
                // The icon will be applied when GLFW commits the first rendered frame.
                xdg_toplevel_icon_v1_destroy(icon);
            }
            wl_buffer_destroy(buffer);
        }
    }
    xdg_toplevel_icon_manager_v1_destroy(manager);
}
