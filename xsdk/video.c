// The game's image on the screen: one textured rectangle, scaled by the GPU to the cabinet's shape.
#include "video.h"

#include <string.h>
#include <time.h>

#include "fba_video_shaders.h"
#include "xsdk/gpu.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/shader.h"
#include "xsdk/texture.h"

enum {
	// An image per front buffer: once one is off screen, the GPU has finished with the image drawn into it.
	// Two show it a refresh sooner than three, if the core and the GPU are done within one.
	BUFFERS = 2,
	SWAP_INTERVAL = 1,
	BEGIN_TIMEOUT_MS = 5000,
	BLACK = 0xFF000000,
	CORNERS = 6,
	VERTEX_FLOATS = 8,
	STRIDE_BYTES = VERTEX_FLOATS * 4,
	UV_OFFSET_BYTES = 8,
	LINES_OFFSET_BYTES = 16,
	TEXEL_OFFSET_BYTES = 24,
	VERTICES_BYTES = CORNERS * STRIDE_BYTES,
};

static const XsdkVertexElement layout[] = {
	{ .usage = XSDK_USAGE_POSITION, .format = XSDK_VERTEX_FLOAT2, .offset_bytes = 0 },
	{ .usage = XSDK_USAGE_TEXCOORD, .format = XSDK_VERTEX_FLOAT2, .offset_bytes = UV_OFFSET_BYTES },
	{ .usage = XSDK_USAGE_TEXCOORD, .usage_index = 1, .format = XSDK_VERTEX_FLOAT2,
		.offset_bytes = LINES_OFFSET_BYTES },
	{ .usage = XSDK_USAGE_TEXCOORD, .usage_index = 2, .format = XSDK_VERTEX_FLOAT2,
		.offset_bytes = TEXEL_OFFSET_BYTES },
};

static XsdkShader vertex_shader;
static XsdkShader pixel_shader;
static bool doubling;	// the pixel shader is Scale2x's
static XsdkTexture textures[BUFFERS];
static XsdkSamplerState sampler_state;
static volatile uint32_t *vertices;
static uint32_t screen_width;
static uint32_t screen_height;
static uint32_t row_bytes;
static uint32_t frame;
static uint32_t work_us;

static bool worked(const char *call, NTSTATUS status)
{
	if (!NT_SUCCESS(status))
		xsdk_log_write("video: %s failed: 0x%08X", call, (unsigned)status);
	return NT_SUCCESS(status);
}

static bool make_rectangle(const VideoImage *image)
{
	// As large as fits the screen in the cabinet's shape; clip space runs from -1 to 1.
	float across = 1.0f;
	float up = 1.0f;
	const float shape = (float)(image->aspect_x * screen_height) / (float)(image->aspect_y * screen_width);
	if (image->size == VIDEO_CABINET) {
		if (shape < 1.0f)
			across = shape;
		else
			up = 1.0f / shape;
	} else if (image->size == VIDEO_WHOLE_PIXELS) {
		const uint32_t wide = image->vertical ? image->height : image->width;
		const uint32_t high = image->vertical ? image->width : image->height;
		uint32_t times = screen_width / wide < screen_height / high ? screen_width / wide : screen_height / high;
		if (times == 0)
			times = 1;
		across = (float)(wide * times) / screen_width;
		up = (float)(high * times) / screen_height;
	}

	static const float corners[CORNERS][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 0, 1 }, { 1, 0 }, { 1, 1 } };
	float data[CORNERS][VERTEX_FLOATS];
	for (uint32_t i = 0; i < CORNERS; i++) {
		const float right = corners[i][0];
		const float down = corners[i][1];
		float u = image->vertical ? 1.0f - down : right;
		float v = image->vertical ? right : down;
		if (image->flipped) {
			u = 1.0f - u;
			v = 1.0f - v;
		}
		// Pixels' centres are on whole coordinates, and texels' half way: half a pixel puts one on the other.
		data[i][0] = across * (2.0f * right - 1.0f) - 1.0f / (float)screen_width;
		data[i][1] = up * (1.0f - 2.0f * down) + 1.0f / (float)screen_height;
		data[i][2] = u;
		data[i][3] = v;
		// How much the shader darkens between the image's rows, and which row this is.
		data[i][4] = (float)image->scanlines / 100.0f;
		data[i][5] = v * image->height;
		data[i][6] = 1.0f / (float)image->width;
		data[i][7] = 1.0f / (float)image->height;
	}
	vertices = xsdk_gpu_alloc(VERTICES_BYTES);
	if (!vertices) {
		xsdk_log_write("video: xsdk_gpu_alloc failed");
		return false;
	}
	// GPU memory takes whole 32-bit stores (xSDK's docs/PITFALLS.md).
	for (uint32_t i = 0; i < VERTICES_BYTES / 4; i++) {
		uint32_t word;
		memcpy(&word, (const uint8_t *)data + i * 4, 4);
		vertices[i] = word;
	}
	xsdk_gpu_invalidate(xsdk_gpu_address(vertices), VERTICES_BYTES);
	return true;
}

bool video_open(const VideoImage *image)
{
	doubling = image->filter == VIDEO_ADVMAME;
	const void *const pixel_container = doubling ? scale2x_frag.container : game_frag.container;
	const uint32_t pixel_bytes = doubling ? scale2x_frag.container_bytes : game_frag.container_bytes;
	if (!worked("xsdk_gpu_open", xsdk_gpu_open())
		|| !worked("loading the vertex shader",
			xsdk_shader_load(&vertex_shader, game_vert.container, game_vert.container_bytes))
		|| !worked("loading the pixel shader",
			xsdk_shader_load(&pixel_shader, pixel_container, pixel_bytes))
		|| !worked("xsdk_shader_set_vertex_layout",
			xsdk_shader_set_vertex_layout(&vertex_shader, layout, sizeof layout / sizeof layout[0],
				(const uint32_t[]){ STRIDE_BYTES })))
		return false;
	for (uint32_t i = 0; i < BUFFERS; i++)
		if (!worked("xsdk_texture_create",
				xsdk_texture_create(&textures[i], XSDK_FORMAT_R5G6B5, image->width, image->height, 1, false)))
			return false;
	// Scale2x compares texels, so it takes them as they are.
	const uint32_t filter = image->filter == VIDEO_SMOOTH ? XSDK_FILTER_LINEAR : XSDK_FILTER_POINT;
	const XsdkSampler sampler = { .mag_filter = filter,
		.min_filter = filter,
		.mip_filter = XSDK_FILTER_POINT,
		.address_u = XSDK_ADDRESS_CLAMP,
		.address_v = XSDK_ADDRESS_CLAMP };
	xsdk_texture_sampler_state(&sampler_state, &sampler);
	row_bytes = image->width * 2;
	if (!worked("xsdk_present_open",
			xsdk_present_open(XSDK_DISPLAY_720P, BUFFERS, SWAP_INTERVAL, &screen_width, &screen_height)))
		return false;
	return make_rectangle(image);
}

static uint64_t now_us(void)
{
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (uint64_t)now.tv_sec * 1000000 + now.tv_nsec / 1000;
}

bool video_show(const uint16_t *pixels)
{
	uint32_t address;
	if (!worked("xsdk_present_begin", xsdk_present_begin(&address, BEGIN_TIMEOUT_MS)))
		return false;
	const uint64_t start = now_us();
	XsdkTexture *const texture = &textures[frame++ % BUFFERS];
	xsdk_texture_upload(texture, 0, pixels, row_bytes);
	xsdk_gpu_invalidate(texture->address, texture->size_bytes);

	xsdk_gpu_set_target(screen_width, screen_height);
	xsdk_gpu_set_shaders(&vertex_shader, &pixel_shader);
	xsdk_built_shader_set_literals(&game_vert);
	xsdk_built_shader_set_literals(doubling ? &scale2x_frag : &game_frag);
	xsdk_gpu_set_texture(doubling ? SCALE2X_FRAG_SAMPLER_0_0 : GAME_FRAG_SAMPLER_0_0, texture, &sampler_state);
	xsdk_gpu_set_vertices(0, xsdk_gpu_address(vertices), VERTICES_BYTES);
	xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST, CORNERS);
	xsdk_gpu_resolve(address, screen_width, screen_height, BLACK);
	xsdk_present_end();
	work_us = (uint32_t)(now_us() - start);
	return true;
}

uint32_t video_work_us(void)
{
	return work_us;
}

uint32_t video_missed(void)
{
	XsdkPresentStats stats;
	xsdk_present_stats(&stats);
	return stats.missed;
}

void video_close(void)
{
	xsdk_present_close();
	for (uint32_t i = 0; i < BUFFERS; i++)
		xsdk_texture_free(&textures[i]);
	xsdk_gpu_free(vertices);
	xsdk_shader_free(&pixel_shader);
	xsdk_shader_free(&vertex_shader);
	worked("xsdk_gpu_close", xsdk_gpu_close());
}
