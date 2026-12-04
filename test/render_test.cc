// edworld render test (2026-11-18, Artur: flying to planets to check each change costs too much): the clouds' volume
// shader (shaders/clouds3d.hlsl) drawn with the system d3d11 into a float target for scenes of several atmospheres -
// from orbit by day and by night (the aurora), at the limb, inside the layer, on the ground (the snow) - its buffer
// made by clouds_values (src/clouds_values.h), the same as the game's draw. Checked by numbers that do not depend on
// the driver (no NaN, clouds on the disc, the aurora at night only and stronger in a storm, no jump between two frames)
// and against reference pictures (test/data/render/*.png, made again on purpose with --update).
// Usage: render_test.exe <out dir> [<reference dir>] [--update] [--shaders <dir>]; exit 0 when all checks pass
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <wincodec.h>

#include "blue_noise.h"
#include "clouds_values.h"
#include "panel_math.h"
#include "precipitation.h"
#include "snow.h"
#include "weather_menu_draw.h"

#include "list_font.h"

#include <imgui.h>
#include <backends/imgui_impl_dx11.h>

#include "clouds3d_ps.h"
#include "clouds3d_vs.h"
#include "clouds_up_ps.h"
#include "clouds_up_vs.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <format>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

// Dear ImGui's failed check (src/imgui_config.h), as the dll's: said, never an abort
auto edworld::imgui_check_failed(char const * what, char const * file, int line) noexcept -> void
  {
  std::printf("FAIL: imgui: check failed: %s (%s:%d)\n", what, file, line);
  }

namespace
  {
  using namespace edworld;

  constexpr UINT width{320u};
  constexpr UINT height{160u};
  int failures{};

  auto check(bool ok, char const * what) -> void
    {
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
    if(not ok)
      ++failures;
    }

  struct vec_t
    {
    float x, y, z;
    };

  auto operator-(vec_t a, vec_t b) -> vec_t { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
  auto operator+(vec_t a, vec_t b) -> vec_t { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
  auto operator*(vec_t a, float s) -> vec_t { return {a.x * s, a.y * s, a.z * s}; }
  auto dot(vec_t a, vec_t b) -> float { return a.x * b.x + a.y * b.y + a.z * b.z; }
  auto cross(vec_t a, vec_t b) -> vec_t { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
  auto normalized(vec_t a) -> vec_t { return a * (1.f / std::sqrt(dot(a, a))); }

  ///\brief one picture: the planet (its frame the world's axes, at the origin), the eye, where it looks, the star
  struct scene_t
    {
    std::string name;
    atmosphere_kind_e kind;
    float radius;      ///< metres
    vec_t eye;         ///< in radii from the planet's centre
    vec_t look;        ///< the point looked at, in radii
    vec_t sun{1.f, 0.f, 0.f};  ///< towards the star
    float activity{-1.f};      ///< aurora_activity, -1 = by the time
    float field{-1.f};         ///< aurora_field
    bool aurora{true};
    bool snow{};
    std::uint32_t precipitation{};  ///< with `snow`: the setting precipitation (W2), 0 = physical
    float intensity{1.f};           ///< clouds_physics_intensity
    float weather{1.f};             ///< clouds_weather
    float fog{};                    ///< fog (W2), 0 = none
    bool by_kind{true};             ///< clouds_by_kind (W3: the overrides without the kind's clouds)
    std::uint32_t lightning{};      ///< lightning (W3), 0 = none
    float dust{};                   ///< dust (W3), 0 = none
    float storm{};                  ///< storm (W4, the storm deck), 0 = none
    bool bolt{true};                ///< false: the bolts' values (160..163) left 0, the flashes' light alone (W4)
    vec_t eye_v{0.f, 0.f, 0.f};     ///< (W5) with `snow`: the eye's way, m/s east, north, up of the ground under it
    float seconds{1000.f};
    float day_fade{1.f};
    float show{1.f};  ///< the picture's brightness (the night's: the aurora seen)
    };

  struct gpu_t
    {
    ID3D11Device * device{};
    ID3D11DeviceContext * ctx{};
    ID3D11VertexShader * vs{};
    ID3D11PixelShader * ps{};
    ID3D11InputLayout * layout{};
    ID3D11Buffer * vb{};
    ID3D11Buffer * ib{};
    UINT index_count{};
    ID3D11Buffer * object{};
    ID3D11Buffer * frame{};
    ID3D11Buffer * clouds{};
    ID3D11ShaderResourceView * depth{};
    ID3D11ShaderResourceView * noise{};
    ID3D11Texture2D * target{};
    ID3D11RenderTargetView * rtv{};
    ID3D11Texture2D * staging{};
    ID3D11RasterizerState * raster{};
    ID3D11DepthStencilState * no_depth{};
    };

  auto make_buffer(ID3D11Device * device, UINT bytes, UINT bind, void const * data = nullptr) -> ID3D11Buffer *
    {
    D3D11_BUFFER_DESC d{};
    d.ByteWidth = bytes;
    d.Usage = D3D11_USAGE_DEFAULT;
    d.BindFlags = bind;
    D3D11_SUBRESOURCE_DATA init{};
    init.pSysMem = data;
    ID3D11Buffer * b{};
    device->CreateBuffer(&d, data ? &init : nullptr, &b);
    return b;
    }

  auto read_file(std::string const & path) -> std::vector<std::uint8_t>
    {
    std::vector<std::uint8_t> bytes;
    if(FILE * const f{std::fopen(path.c_str(), "rb")})
      {
      std::uint8_t buf[65536];
      for(std::size_t n; (n = std::fread(buf, 1, sizeof buf, f)) != 0;)
        bytes.insert(bytes.end(), buf, buf + n);
      std::fclose(f);
      }
    return bytes;
    }

  ///\brief the size in bytes of the constant buffer `name` as the shader's bytecode declares it (its RDEF chunk: the
  /// buffers' count and place, then 24 bytes each: name's place, variables' count and place, size, flags, type); 0 when
  /// not found
  auto cbuffer_bytes(std::uint8_t const * code, std::size_t size, std::string_view name) -> std::uint32_t
    {
    auto const u32{[&](std::size_t at) -> std::uint32_t
                     {
                       std::uint32_t v{};
                       if(at + 4u <= size)
                         std::memcpy(&v, code + at, 4u);
                       return v;
                     }};
    if(size < 32u or std::memcmp(code, "DXBC", 4u) != 0)
      return 0u;
    std::uint32_t const chunks{u32(28u)};
    for(std::uint32_t c{}; c != chunks; ++c)
      {
      std::size_t const chunk{u32(32u + 4u * c)};
      if(chunk + 8u > size or std::memcmp(code + chunk, "RDEF", 4u) != 0)
        continue;
      std::size_t const data{chunk + 8u};
      std::uint32_t const count{u32(data)}, first{u32(data + 4u)};
      for(std::uint32_t b{}; b != count; ++b)
        {
        std::size_t const desc{data + first + 24u * b};
        std::size_t const at{data + u32(desc)};
        if(at + name.size() < size and std::memcmp(code + at, name.data(), name.size()) == 0 and code[at + name.size()] == 0u)
          return u32(desc + 12u);
        }
      }
    return 0u;
    }

  ///\brief shaders: edworld's own (built in), or another's from <dir>\clouds3d_vs.cso and clouds3d_ps.cso (an older
  /// build's, to compare)
  auto make_gpu(std::string const & shaders) -> gpu_t
    {
    gpu_t g{};
    std::vector<std::uint8_t> vs_code(g_clouds3d_vs, g_clouds3d_vs + sizeof g_clouds3d_vs);
    std::vector<std::uint8_t> ps_code(g_clouds3d_ps, g_clouds3d_ps + sizeof g_clouds3d_ps);
    if(not shaders.empty())
      {
      vs_code = read_file(shaders + "\\clouds3d_vs.cso");
      ps_code = read_file(shaders + "\\clouds3d_ps.cso");
      }
    D3D_FEATURE_LEVEL level{};
    if(FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &g.device, &level,
                                &g.ctx)))
      return g;
    if(vs_code.empty() or ps_code.empty())
      return g;
    g.device->CreateVertexShader(vs_code.data(), vs_code.size(), nullptr, &g.vs);
    g.device->CreatePixelShader(ps_code.data(), ps_code.size(), nullptr, &g.ps);
    D3D11_INPUT_ELEMENT_DESC const element{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0};
    g.device->CreateInputLayout(&element, 1, vs_code.data(), vs_code.size(), &g.layout);
    // a unit sphere, as the game's shell
    constexpr int rings{48}, sectors{96};
    std::vector<float> vertices;
    std::vector<std::uint32_t> indices;
    for(int r{}; r <= rings; ++r)
      for(int s{}; s <= sectors; ++s)
        {
        float const theta{3.14159265f * static_cast<float>(r) / rings};
        float const phi{6.2831853f * static_cast<float>(s) / sectors};
        vertices.insert(vertices.end(), {std::sin(theta) * std::cos(phi), std::cos(theta), std::sin(theta) * std::sin(phi)});
        }
    for(int r{}; r != rings; ++r)
      for(int s{}; s != sectors; ++s)
        {
        std::uint32_t const a{static_cast<std::uint32_t>(r * (sectors + 1) + s)}, b{a + sectors + 1u};
        indices.insert(indices.end(), {a, b, a + 1u, a + 1u, b, b + 1u});
        }
    g.index_count = static_cast<UINT>(indices.size());
    g.vb = make_buffer(g.device, static_cast<UINT>(vertices.size() * sizeof(float)), D3D11_BIND_VERTEX_BUFFER, vertices.data());
    g.ib = make_buffer(g.device, static_cast<UINT>(indices.size() * sizeof(std::uint32_t)), D3D11_BIND_INDEX_BUFFER, indices.data());
    g.object = make_buffer(g.device, 13u * 16u, D3D11_BIND_CONSTANT_BUFFER);
    g.frame = make_buffer(g.device, 336u * 16u, D3D11_BIND_CONSTANT_BUFFER);
    g.clouds = make_buffer(g.device, static_cast<UINT>(clouds_value_count * sizeof(float)), D3D11_BIND_CONSTANT_BUFFER);
    // the scene's depth: nothing in front (reversed depth, 0 = far)
    {
    D3D11_TEXTURE2D_DESC t{};
    t.Width = width;
    t.Height = height;
    t.MipLevels = t.ArraySize = 1;
    t.Format = DXGI_FORMAT_R32_FLOAT;
    t.SampleDesc.Count = 1;
    t.Usage = D3D11_USAGE_DEFAULT;
    t.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    std::vector<float> zero(width * height, 0.f);
    D3D11_SUBRESOURCE_DATA init{zero.data(), width * sizeof(float), 0};
    ID3D11Texture2D * tex{};
    g.device->CreateTexture2D(&t, &init, &tex);
    if(tex)
      {
      g.device->CreateShaderResourceView(tex, nullptr, &g.depth);
      tex->Release();
      }
    }
    // the blue noise, as edworld makes it
    {
    auto const ranks{blue_noise_ranks(64)};
    std::vector<std::uint16_t> texels(ranks.size());
    for(std::size_t i{}; i != ranks.size(); ++i)
      texels[i] = static_cast<std::uint16_t>(ranks[i] * 65535u / (ranks.size() - 1u));
    D3D11_TEXTURE2D_DESC t{};
    t.Width = t.Height = 64;
    t.MipLevels = t.ArraySize = 1;
    t.Format = DXGI_FORMAT_R16_UNORM;
    t.SampleDesc.Count = 1;
    t.Usage = D3D11_USAGE_IMMUTABLE;
    t.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA init{texels.data(), 64u * sizeof(std::uint16_t), 0};
    ID3D11Texture2D * tex{};
    g.device->CreateTexture2D(&t, &init, &tex);
    if(tex)
      {
      g.device->CreateShaderResourceView(tex, nullptr, &g.noise);
      tex->Release();
      }
    }
    D3D11_TEXTURE2D_DESC t{};
    t.Width = width;
    t.Height = height;
    t.MipLevels = t.ArraySize = 1;
    t.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    t.SampleDesc.Count = 1;
    t.Usage = D3D11_USAGE_DEFAULT;
    t.BindFlags = D3D11_BIND_RENDER_TARGET;
    g.device->CreateTexture2D(&t, nullptr, &g.target);
    if(g.target)
      g.device->CreateRenderTargetView(g.target, nullptr, &g.rtv);
    t.Usage = D3D11_USAGE_STAGING;
    t.BindFlags = 0;
    t.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    g.device->CreateTexture2D(&t, nullptr, &g.staging);
    D3D11_RASTERIZER_DESC raster{};
    raster.FillMode = D3D11_FILL_SOLID;
    raster.CullMode = D3D11_CULL_NONE;
    g.device->CreateRasterizerState(&raster, &g.raster);
    D3D11_DEPTH_STENCIL_DESC depth{};
    depth.DepthEnable = FALSE;
    g.device->CreateDepthStencilState(&depth, &g.no_depth);
    return g;
    }

  ///\brief the scene's constants written and the volume's pipeline bound, for a picture view_w x view_h (pixel: 2
  /// when the volume is drawn at half size, as in the game); the target, the viewport and t0 are the caller's
  auto set_scene(gpu_t const & g, scene_t const & s, UINT view_w, UINT view_h, float pixel) -> void
    {
    float const r{s.radius};
    vec_t const eye{s.eye * r};
    vec_t const forward{normalized(s.look * r - eye)};
    // the up of the picture: the planet's y from afar, the local up near the ground (the horizon level)
    bool const near_ground{dot(s.eye, s.eye) < 1.2f * 1.2f};
    vec_t const up_hint{near_ground ? normalized(s.eye)
                                    : std::fabs(forward.y) > 0.95f ? vec_t{0.f, 0.f, 1.f} : vec_t{0.f, 1.f, 0.f}};
    vec_t const right{normalized(cross(up_hint, forward))};
    vec_t const up{cross(forward, right)};
    float const sy{1.f / std::tan(0.5f * 1.0471976f)};  // 60 degrees high
    float const sx{sy * static_cast<float>(view_h) / static_cast<float>(view_w)};

    // the game's object constants: rows 9..11 the sphere turned (none here), scaled to the radius and placed from the eye
    std::array<float, 13 * 4> object{};
    vec_t const centre{vec_t{0.f, 0.f, 0.f} - eye};
    float const rows[3][4]{{r, 0.f, 0.f, centre.x}, {0.f, r, 0.f, centre.y}, {0.f, 0.f, r, centre.z}};
    for(int i{}; i != 3; ++i)
      for(int k{}; k != 4; ++k)
        object[(9 + i) * 4 + k] = rows[i][k];
    // the frame's: 270..273 the projection (reversed depth, from the eye's axes), 291 the light's way, 293 its colour
    // (a G star), 90 y the exposure, 126 the radius and the game's fade
    std::vector<float> frame(336 * 4, 0.f);
    float const rx[3]{right.x, right.y, right.z}, ux[3]{up.x, up.y, up.z}, fx[3]{forward.x, forward.y, forward.z};
    for(int i{}; i != 3; ++i)
      {
      frame[(270 + i) * 4 + 0] = sx * rx[i];
      frame[(270 + i) * 4 + 1] = sy * ux[i];
      frame[(270 + i) * 4 + 2] = 0.f;
      frame[(270 + i) * 4 + 3] = fx[i];
      }
    frame[273 * 4 + 2] = 1.f;
    vec_t const sun{normalized(s.sun)};
    frame[291 * 4 + 0] = -sun.x;
    frame[291 * 4 + 1] = -sun.y;
    frame[291 * 4 + 2] = -sun.z;
    frame[293 * 4 + 0] = 480.f;
    frame[293 * 4 + 1] = 468.f;
    frame[293 * 4 + 2] = 440.f;
    frame[90 * 4 + 1] = 0.004f;
    frame[126 * 4 + 0] = r;
    frame[126 * 4 + 2] = 1.f;

    settings_t settings{};
    settings.aurora = s.aurora;
    settings.aurora_activity = s.activity;
    settings.aurora_field = s.field;
    settings.clouds_physics_intensity = s.intensity;
    settings.clouds_weather = s.weather;
    settings.fog = s.fog;
    settings.clouds_by_kind = s.by_kind ? 1u : 0u;
    settings.lightning = s.lightning;
    settings.dust = s.dust;
    settings.storm = s.storm;
    settings.precipitation = s.snow ? s.precipitation : 0u;
    clouds_planet_t planet{};
    planet.kind = s.kind;
    planet.radius = r;
    planet.kind_weight = 1.f;
    planet.day_s = 30.f * 3600.f;
    planet.day_fade = s.day_fade;
    planet.spin = -1.f;
    planet.light_rg = 480.f / 468.f;
    planet.light_bg = 440.f / 468.f;
    planet.light_g = 468.f;
    planet.utc_s = 1.8e9;
    clouds_frame_t now{};
    now.seconds = s.seconds;
    now.flicker_s = s.seconds;
    now.port_width = static_cast<float>(view_w);
    now.pixel = pixel;
    if(s.snow)
      {
      // on foot, under the clouds: the crystals of the kind (precipitation 0), or the override's snow or rain (W2), the
      // eye still at its reference; as hooks.cc atmo_snow_values gives them
      precipitation_values_t const p{precipitation_values(precipitation_of(s.kind, false, s.precipitation, true, 1.f, 1.f), 1.3)};
      now.snow[0] = p.under;
      now.snow[1] = p.clear;
      now.snow[2] = p.fall;
      now.snow[9] = snow_parts_all + 4.f;
      now.snow[6] = s.eye_v.x;
      now.snow[7] = s.eye_v.y;
      now.snow[8] = s.eye_v.z;
      now.precip_streak = p.streak;
      }
    std::array<float, clouds_value_count> values{};
    (void)clouds_values(settings, settings, planet, now, values);
    if(not s.bolt)
      std::fill(values.begin() + 160, values.begin() + 164, 0.f);

    g.ctx->UpdateSubresource(g.object, 0, nullptr, object.data(), 0, 0);
    g.ctx->UpdateSubresource(g.frame, 0, nullptr, frame.data(), 0, 0);
    g.ctx->UpdateSubresource(g.clouds, 0, nullptr, values.data(), 0, 0);
    g.ctx->RSSetState(g.raster);
    g.ctx->OMSetDepthStencilState(g.no_depth, 0);
    g.ctx->OMSetBlendState(nullptr, nullptr, 0xffffffffu);
    UINT const stride{12u}, offset{0u};
    g.ctx->IASetVertexBuffers(0, 1, &g.vb, &stride, &offset);
    g.ctx->IASetIndexBuffer(g.ib, DXGI_FORMAT_R32_UINT, 0);
    g.ctx->IASetInputLayout(g.layout);
    g.ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    g.ctx->VSSetShader(g.vs, nullptr, 0);
    g.ctx->PSSetShader(g.ps, nullptr, 0);
    ID3D11Buffer * const buffers[2]{g.object, g.frame};
    g.ctx->VSSetConstantBuffers(0, 2, buffers);
    g.ctx->PSSetConstantBuffers(0, 2, buffers);
    g.ctx->VSSetConstantBuffers(4, 1, &g.clouds);
    g.ctx->PSSetConstantBuffers(4, 1, &g.clouds);
    g.ctx->PSSetShaderResources(2, 1, &g.noise);
    }

  ///\brief the scene drawn: premultiplied colour and cover, width x height x 4 floats; `depth` the scene's depth (W3), none:
  /// nothing in front
  auto draw(gpu_t const & g, scene_t const & s, ID3D11ShaderResourceView * depth = nullptr) -> std::vector<float>
    {
    set_scene(g, s, width, height, 1.f);
    float const clear[4]{};
    g.ctx->ClearRenderTargetView(g.rtv, clear);
    g.ctx->OMSetRenderTargets(1, &g.rtv, nullptr);
    D3D11_VIEWPORT const port{0.f, 0.f, static_cast<float>(width), static_cast<float>(height), 0.f, 1.f};
    g.ctx->RSSetViewports(1, &port);
    g.ctx->PSSetShaderResources(0, 1, depth ? &depth : &g.depth);
    g.ctx->DrawIndexed(g.index_count, 0, 0);
    g.ctx->CopyResource(g.staging, g.target);
    std::vector<float> out(width * height * 4u, 0.f);
    D3D11_MAPPED_SUBRESOURCE m{};
    if(SUCCEEDED(g.ctx->Map(g.staging, 0, D3D11_MAP_READ, 0, &m)))
      {
      for(UINT y{}; y != height; ++y)
        std::memcpy(out.data() + y * width * 4u, static_cast<std::uint8_t const *>(m.pData) + y * m.RowPitch, width * 16u);
      g.ctx->Unmap(g.staging, 0);
      }
    return out;
    }

  struct measure_t
    {
    bool finite{true};
    double cover{};  ///< the mean cover
    double light{};  ///< the mean of r + g + b
    };

  auto measure(std::vector<float> const & p) -> measure_t
    {
    measure_t m{};
    for(std::size_t i{}; i != p.size(); i += 4u)
      {
      for(std::size_t k{}; k != 4u; ++k)
        if(not std::isfinite(p[i + k]))
          m.finite = false;
      m.cover += p[i + 3];
      m.light += p[i] + p[i + 1] + p[i + 2];
      }
    double const n{static_cast<double>(p.size() / 4u)};
    m.cover /= n;
    m.light /= n;
    return m;
    }

  auto mean_difference(std::vector<float> const & a, std::vector<float> const & b) -> double
    {
    double sum{};
    for(std::size_t i{}; i != a.size(); ++i)
      sum += std::fabs(a[i] - b[i]);
    return sum / static_cast<double>(a.size());
    }

  ///\brief W3 (W2 finding 3): a scene's near depth for the ground fog's fixture: the ground under the eye as a plane 2 m
  /// below it, and a box standing on it 200 m ahead (190..210 m along the level way the eye looks, 10..50 m to its
  /// right, 60 m high). The depth reversed as the game keeps it (1 / the distance along the view, as set_scene's
  /// projection gives it), each pixel what it shows (0 sky, 1 ground, 2 the box) and the view made of it
  struct near_depth_t
    {
    std::vector<float> depth;
    std::vector<std::uint8_t> what;
    ID3D11ShaderResourceView * view{};
    };

  auto make_near_depth(gpu_t const & g, scene_t const & s) -> near_depth_t
    {
    near_depth_t n{};
    n.depth.assign(std::size_t{width} * height, 0.f);
    n.what.assign(std::size_t{width} * height, 0u);
    // the camera as set_scene makes it
    float const r{s.radius};
    vec_t const eye{s.eye * r};
    vec_t const forward{normalized(s.look * r - eye)};
    vec_t const up_hint{normalized(s.eye)};
    vec_t const right{normalized(cross(up_hint, forward))};
    vec_t const up{cross(forward, right)};
    float const sy{1.f / std::tan(0.5f * 1.0471976f)};
    float const sx{sy * static_cast<float>(height) / static_cast<float>(width)};
    vec_t const n_up{up_hint};
    vec_t const level{normalized(forward - n_up * dot(forward, n_up))};
    vec_t const side{cross(n_up, level)};  // to the right of the level way
    float const lo[3]{190.f, 10.f, -2.f}, hi[3]{210.f, 50.f, 58.f};
    for(UINT y{}; y != height; ++y)
      for(UINT x{}; x != width; ++x)
        {
        float const a{((static_cast<float>(x) + 0.5f) / static_cast<float>(width) * 2.f - 1.f) / sx};
        float const b{(1.f - (static_cast<float>(y) + 0.5f) / static_cast<float>(height) * 2.f) / sy};
        vec_t const d{forward + right * a + up * b};  // one metre along the view a step
        float best{1e30f};
        std::uint8_t what{};
        float const down{dot(d, n_up)};
        if(down < 0.f)
          {
          best = 2.f / -down;
          what = 1u;
          }
        float const dl[3]{dot(d, level), dot(d, side), down};
        float t0{0.f}, t1{1e30f};
        for(int k{}; k != 3; ++k)
          {
          if(std::fabs(dl[k]) < 1e-9f)
            {
            if(0.f < lo[k] or 0.f > hi[k])
              t0 = 1e30f;
            continue;
            }
          float const ta{lo[k] / dl[k]}, tb{hi[k] / dl[k]};
          t0 = std::max(t0, std::min(ta, tb));
          t1 = std::min(t1, std::max(ta, tb));
          }
        if(t0 <= t1 and t0 > 0.f and t0 < best)
          {
          best = t0;
          what = 2u;
          }
        if(what != 0u)
          {
          n.depth[std::size_t{y} * width + x] = 1.f / best;
          n.what[std::size_t{y} * width + x] = what;
          }
        }
    D3D11_TEXTURE2D_DESC t{};
    t.Width = width;
    t.Height = height;
    t.MipLevels = t.ArraySize = 1;
    t.Format = DXGI_FORMAT_R32_FLOAT;
    t.SampleDesc.Count = 1;
    t.Usage = D3D11_USAGE_DEFAULT;
    t.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA init{n.depth.data(), width * sizeof(float), 0};
    ID3D11Texture2D * tex{};
    g.device->CreateTexture2D(&t, &init, &tex);
    if(tex)
      {
      g.device->CreateShaderResourceView(tex, nullptr, &n.view);
      tex->Release();
      }
    return n;
    }

  ///\brief how much the ground fog alone covers at each pixel: from the cover with it and without it (a = f + (1 - f) c)
  auto fog_share(std::vector<float> const & with, std::vector<float> const & without, std::size_t pixel) -> double
    {
    double const a{with[pixel * 4u + 3u]}, c{without[pixel * 4u + 3u]};
    return c < 0.999 ? (a - c) / (1. - c) : 0.;
  }

  ///\brief the picture as 8 bits a channel over black (premultiplied), the colour brought up so it is seen
  auto to_rgb8(std::vector<float> const & p, float show) -> std::vector<std::uint8_t>
    {
    std::vector<std::uint8_t> out(width * height * 3u);
    for(std::size_t i{}, o{}; i != p.size(); i += 4u, o += 3u)
      for(std::size_t k{}; k != 3u; ++k)
        {
        float const v{std::sqrt(std::max(p[i + k] * show, 0.f))};  // a gamma of 2
        out[o + k] = static_cast<std::uint8_t>(std::lround(std::min(v, 1.f) * 255.f));
        }
    return out;
    }

  auto wic() -> IWICImagingFactory *
    {
    static IWICImagingFactory * factory{[]
                                          {
                                            IWICImagingFactory * f{};
                                            CoInitializeEx(nullptr, COINIT_MULTITHREADED);
                                            CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                                             IID_PPV_ARGS(&f));
                                            return f;
                                          }()};
    return factory;
    }

  auto write_png(std::wstring const & path, std::vector<std::uint8_t> const & rgb, UINT pw = width, UINT ph = height) -> bool
    {
    IWICImagingFactory * const f{wic()};
    if(not f)
      return false;
    IWICStream * stream{};
    IWICBitmapEncoder * encoder{};
    IWICBitmapFrameEncode * frame{};
    bool ok{SUCCEEDED(f->CreateStream(&stream)) and SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE))
            and SUCCEEDED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder))
            and SUCCEEDED(encoder->Initialize(stream, WICBitmapEncoderNoCache))
            and SUCCEEDED(encoder->CreateNewFrame(&frame, nullptr)) and SUCCEEDED(frame->Initialize(nullptr))
            and SUCCEEDED(frame->SetSize(pw, ph))};
    // PNG's encoder takes blue first
    WICPixelFormatGUID format{GUID_WICPixelFormat24bppBGR};
    ok = ok and SUCCEEDED(frame->SetPixelFormat(&format)) and IsEqualGUID(format, GUID_WICPixelFormat24bppBGR);
    std::vector<std::uint8_t> row_major{rgb};
    for(std::size_t i{}; i + 2u < row_major.size(); i += 3u)
      std::swap(row_major[i], row_major[i + 2u]);
    ok = ok and SUCCEEDED(frame->WritePixels(ph, pw * 3u, static_cast<UINT>(row_major.size()), row_major.data()))
         and SUCCEEDED(frame->Commit()) and SUCCEEDED(encoder->Commit());
    for(IUnknown * u: std::initializer_list<IUnknown *>{frame, encoder, stream})
      if(u)
        u->Release();
    return ok;
    }

  auto read_png(std::wstring const & path, std::vector<std::uint8_t> & rgb, UINT pw = width, UINT ph = height) -> bool
    {
    IWICImagingFactory * const f{wic()};
    if(not f)
      return false;
    IWICBitmapDecoder * decoder{};
    IWICBitmapFrameDecode * frame{};
    IWICFormatConverter * converter{};
    UINT w{}, h{};
    bool ok{SUCCEEDED(f->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder))
            and SUCCEEDED(decoder->GetFrame(0, &frame)) and SUCCEEDED(frame->GetSize(&w, &h)) and w == pw and h == ph
            and SUCCEEDED(f->CreateFormatConverter(&converter))
            and SUCCEEDED(converter->Initialize(frame, GUID_WICPixelFormat24bppBGR, WICBitmapDitherTypeNone, nullptr, 0.,
                                                WICBitmapPaletteTypeCustom))};
    rgb.assign(std::size_t{pw} * ph * 3u, 0u);
    ok = ok and SUCCEEDED(converter->CopyPixels(nullptr, pw * 3u, static_cast<UINT>(rgb.size()), rgb.data()));
    for(std::size_t i{}; i + 2u < rgb.size(); i += 3u)
      std::swap(rgb[i], rgb[i + 2u]);
    for(IUnknown * u: std::initializer_list<IUnknown *>{converter, frame, decoder})
      if(u)
        u->Release();
    return ok;
    }


  ///\brief the weather menu (src/weather_menu_draw.h) as the game gets it: Dear ImGui's D3D11 backend with edworld's
  /// shaders, the list's font, the text size of build_info_after for this height, over a sky-like gradient; the menu
  /// open on clouds_cyclones with the Storm preset's values but the tint changed (Custom), the ranges from the table
  /// of settings (src/settings_log.cc). RGB8, menu_width x menu_height; empty when something could not be made. W3: the
  /// picture's size and the line selected given (the rows scroll in a low picture, W2 finding 2)
  ///\brief W5 criterion 2: the cost of one more draw of the menu's draw data, as panel_patch.cc menu_redraw does after
  /// each later draw of the game to the back buffer (its state kept and put back not counted): medians over 100 draws
  struct menu_bench_t
    {
    double gpu_ms{}, cpu_ms{};
    int vertices{}, indices{};
    };

  auto draw_menu(ID3D11Device * device, ID3D11DeviceContext * ctx, UINT menu_width, UINT menu_height, std::size_t selected, int times = 1,
                 menu_bench_t * bench = nullptr) -> std::vector<std::uint8_t>
    {
    std::vector<std::uint8_t> rgb;
    D3D11_TEXTURE2D_DESC d{};
    d.Width = menu_width;
    d.Height = menu_height;
    d.MipLevels = d.ArraySize = 1;
    d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_DEFAULT;
    d.BindFlags = D3D11_BIND_RENDER_TARGET;
    ID3D11Texture2D * target{};
    ID3D11RenderTargetView * rtv{};
    ID3D11Texture2D * staging{};
    ID3D11Texture2D * white_tex{};
    ID3D11ShaderResourceView * white{};
    ID3D11Buffer * gate{};
    bool ok{SUCCEEDED(device->CreateTexture2D(&d, nullptr, &target)) and SUCCEEDED(device->CreateRenderTargetView(target, nullptr, &rtv))};
    d.Usage = D3D11_USAGE_STAGING;
    d.BindFlags = 0;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ok = ok and SUCCEEDED(device->CreateTexture2D(&d, nullptr, &staging));
    // the shader's gate (shaders/imgui.hlsl): an opaque texel at t1 and an empty box at b0, as build_info_after binds
    std::uint32_t const opaque{0xffffffffu};
    D3D11_TEXTURE2D_DESC wd{};
    wd.Width = wd.Height = wd.MipLevels = wd.ArraySize = 1;
    wd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    wd.SampleDesc.Count = 1;
    wd.Usage = D3D11_USAGE_IMMUTABLE;
    wd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA const wi{&opaque, 4u, 0u};
    ok = ok and SUCCEEDED(device->CreateTexture2D(&wd, &wi, &white_tex)) and SUCCEEDED(device->CreateShaderResourceView(white_tex, nullptr, &white));
    std::int32_t const zero[8]{};
    D3D11_BUFFER_DESC gd{};
    gd.ByteWidth = sizeof zero;
    gd.Usage = D3D11_USAGE_IMMUTABLE;
    gd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    D3D11_SUBRESOURCE_DATA const gi{zero, 0u, 0u};
    ok = ok and SUCCEEDED(device->CreateBuffer(&gd, &gi, &gate));

    ImGuiContext * const imgui{ImGui::CreateContext()};
    ImGuiIO & io{ImGui::GetIO()};
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouse | ImGuiConfigFlags_NoMouseCursorChange | ImGuiConfigFlags_NoKeyboard;
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;
    static ImWchar const ranges[]{0x0020, 0x017F, 0};
    ImFont * const font{io.Fonts->AddFontFromMemoryTTF(const_cast<std::uint8_t *>(font::list_font), static_cast<int>(font::list_font_size),
                                                       std::clamp(settings_t{}.list_text, 8.f, 64.f), &cfg, ranges)};
    ok = ok and font and ImGui_ImplDX11_Init(device, ctx) and ImGui_ImplDX11_CreateDeviceObjects();
    if(ok)
      {
      float const sw{static_cast<float>(menu_width)}, sh{static_cast<float>(menu_height)};
      float const size{std::clamp(std::round(sh * 0.011f), 12.f, 48.f)};  // build_info_after's
      io.DisplaySize = ImVec2{sw, sh};
      io.DeltaTime = 1.f / 60.f;
      ImGui_ImplDX11_NewFrame();
      ImGui::NewFrame();
      ImDrawList * const dl{ImGui::GetBackgroundDrawList()};
      dl->AddRectFilledMultiColor(ImVec2{0.f, 0.f}, ImVec2{sw, sh}, IM_COL32(40, 70, 120, 255), IM_COL32(40, 70, 120, 255),
                                  IM_COL32(190, 170, 150, 255), IM_COL32(190, 170, 150, 255));
      dl->AddCircleFilled(ImVec2{sw * 0.7f, sh * 0.55f}, sh * 0.3f, IM_COL32(230, 230, 225, 255), 64);
      weather_values_t now{weather_presets[3].values};
      now[static_cast<std::size_t>(weather_row_e::tint)] = 1.5f;
      std::array<std::string_view, weather_row_count> table_ranges{};
      for(std::size_t i{}; i != weather_row_count; ++i)
        table_ranges[i] = menu_setting_range(weather_rows[i].key);
      // W5 criterion 4: the header as on the SulphurDioxide planet of Graham's flights (its volume drawn)
      menu_view_t const view{make_menu_view(now, weather_physical, selected, 3u, "F10", table_ranges,
                                            menu_atmosphere_t{atmosphere_kind_e::sulphur_dioxide, 2892152.f, menu_clouds_e::volume})};
      hud_span_t const hud{hud_span(menu_width, menu_height)};
      // W4: `times` draws in the frame, as the label's frame may run more than once a presented frame
      for(int t{}; t != times; ++t)
        draw_menu_view(dl, font, size, static_cast<float>(hud.left) + std::round(size * 1.5f), std::round(sh * 0.2f), view, sh - std::round(size * 1.5f));
      ImGui::Render();
      ctx->OMSetRenderTargets(1, &rtv, nullptr);
      ctx->PSSetShaderResources(1, 1, &white);
      ctx->PSSetConstantBuffers(0, 1, &gate);
      ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
      if(bench)
        {
        ID3D11Query * disjoint{};
        ID3D11Query * begin{};
        ID3D11Query * end{};
        D3D11_QUERY_DESC q{};
        q.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;
        device->CreateQuery(&q, &disjoint);
        q.Query = D3D11_QUERY_TIMESTAMP;
        device->CreateQuery(&q, &begin);
        device->CreateQuery(&q, &end);
        LARGE_INTEGER frequency{};
        QueryPerformanceFrequency(&frequency);
        std::vector<double> gpu, cpu;
        for(int i{}; disjoint and begin and end and i != 110; ++i)
          {
          ctx->Begin(disjoint);
          ctx->End(begin);
          LARGE_INTEGER c0{}, c1{};
          QueryPerformanceCounter(&c0);
          ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
          QueryPerformanceCounter(&c1);
          ctx->End(end);
          ctx->End(disjoint);
          D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj{};
          UINT64 a{}, b{};
          while(ctx->GetData(disjoint, &dj, sizeof dj, 0) != S_OK)
            Sleep(0);
          while(ctx->GetData(begin, &a, sizeof a, 0) != S_OK)
            Sleep(0);
          while(ctx->GetData(end, &b, sizeof b, 0) != S_OK)
            Sleep(0);
          if(i >= 10 and not dj.Disjoint and dj.Frequency and b >= a)
            {
            gpu.push_back(static_cast<double>(b - a) * 1000. / static_cast<double>(dj.Frequency));
            cpu.push_back(static_cast<double>(c1.QuadPart - c0.QuadPart) * 1000. / static_cast<double>(frequency.QuadPart));
            }
          }
        if(not gpu.empty())
          {
          std::sort(gpu.begin(), gpu.end());
          std::sort(cpu.begin(), cpu.end());
          bench->gpu_ms = gpu[gpu.size() / 2u];
          bench->cpu_ms = cpu[cpu.size() / 2u];
          }
        bench->vertices = ImGui::GetDrawData()->TotalVtxCount;
        bench->indices = ImGui::GetDrawData()->TotalIdxCount;
        for(IUnknown * u: std::initializer_list<IUnknown *>{end, begin, disjoint})
          if(u)
            u->Release();
        }
      ctx->CopyResource(staging, target);
      D3D11_MAPPED_SUBRESOURCE m{};
      if(SUCCEEDED(ctx->Map(staging, 0, D3D11_MAP_READ, 0, &m)))
        {
        rgb.resize(std::size_t{menu_width} * menu_height * 3u);
        for(UINT y{}; y != menu_height; ++y)
          for(UINT x{}; x != menu_width; ++x)
            for(UINT k{}; k != 3u; ++k)
              rgb[(std::size_t{y} * menu_width + x) * 3u + k] = static_cast<std::uint8_t const *>(m.pData)[y * m.RowPitch + x * 4u + k];
        ctx->Unmap(staging, 0);
        }
      ImGui_ImplDX11_Shutdown();
      }
    ImGui::DestroyContext(imgui);
    for(IUnknown * u: std::initializer_list<IUnknown *>{gate, white, white_tex, staging, rtv, target})
      if(u)
        u->Release();
    return rgb;
    }

  ///\brief the time on the graphics card of the clouds as the game's draw does them (hooks.cc draw_volume): the copy
  /// of the picture's depth, the volume at half size into a cleared target, then laid over the picture full size; the
  /// median over `frames` after a few unmeasured, in ms, and the volume pass's pixels (millions), as `clouds gpu 5s`
  struct bench_t
    {
    double median_ms{}, min_ms{}, megapixels{};
    };

  auto bench(gpu_t const & g, scene_t const & s, UINT full_w, UINT full_h, int frames) -> bench_t
    {
    bench_t result{};
    UINT const half_w{full_w / 2u}, half_h{full_h / 2u};
    auto const texture{[&](UINT w, UINT h, DXGI_FORMAT f, UINT bind) -> ID3D11Texture2D *
                         {
                           D3D11_TEXTURE2D_DESC d{};
                           d.Width = w;
                           d.Height = h;
                           d.MipLevels = d.ArraySize = 1;
                           d.Format = f;
                           d.SampleDesc.Count = 1;
                           d.BindFlags = bind;
                           ID3D11Texture2D * tex{};
                           g.device->CreateTexture2D(&d, nullptr, &tex);
                           return tex;
                         }};
    // the picture's depth: nothing in front (reversed depth, 0 = far), as the render test's
    ID3D11Texture2D * depth_src{};
    {
    D3D11_TEXTURE2D_DESC d{};
    d.Width = full_w;
    d.Height = full_h;
    d.MipLevels = d.ArraySize = 1;
    d.Format = DXGI_FORMAT_R32_FLOAT;
    d.SampleDesc.Count = 1;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    std::vector<float> zero(static_cast<std::size_t>(full_w) * full_h, 0.f);
    D3D11_SUBRESOURCE_DATA init{zero.data(), static_cast<UINT>(full_w * sizeof(float)), 0};
    g.device->CreateTexture2D(&d, &init, &depth_src);
    }
    ID3D11Texture2D * const depth_copy{texture(full_w, full_h, DXGI_FORMAT_R32_FLOAT, D3D11_BIND_SHADER_RESOURCE)};
    ID3D11Texture2D * const half{texture(half_w, half_h, DXGI_FORMAT_R16G16B16A16_FLOAT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE)};
    ID3D11Texture2D * const full{texture(full_w, full_h, DXGI_FORMAT_R16G16B16A16_FLOAT, D3D11_BIND_RENDER_TARGET)};
    ID3D11ShaderResourceView * depth_view{};
    ID3D11ShaderResourceView * half_view{};
    ID3D11RenderTargetView * half_rtv{};
    ID3D11RenderTargetView * full_rtv{};
    ID3D11VertexShader * up_vs{};
    ID3D11PixelShader * up_ps{};
    ID3D11BlendState * over{};
    if(depth_copy)
      g.device->CreateShaderResourceView(depth_copy, nullptr, &depth_view);
    if(half)
      {
      g.device->CreateShaderResourceView(half, nullptr, &half_view);
      g.device->CreateRenderTargetView(half, nullptr, &half_rtv);
      }
    if(full)
      g.device->CreateRenderTargetView(full, nullptr, &full_rtv);
    g.device->CreateVertexShader(g_clouds_up_vs, sizeof g_clouds_up_vs, nullptr, &up_vs);
    g.device->CreatePixelShader(g_clouds_up_ps, sizeof g_clouds_up_ps, nullptr, &up_ps);
    D3D11_BLEND_DESC blend{};
    blend.RenderTarget[0].BlendEnable = TRUE;
    blend.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
    blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
    blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    g.device->CreateBlendState(&blend, &over);
    ID3D11Query * disjoint{};
    ID3D11Query * begin{};
    ID3D11Query * end{};
    ID3D11Query * stats{};
    D3D11_QUERY_DESC q{};
    q.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;
    g.device->CreateQuery(&q, &disjoint);
    q.Query = D3D11_QUERY_TIMESTAMP;
    g.device->CreateQuery(&q, &begin);
    g.device->CreateQuery(&q, &end);
    q.Query = D3D11_QUERY_PIPELINE_STATISTICS;
    g.device->CreateQuery(&q, &stats);
    bool const ready{depth_src and depth_view and half_rtv and half_view and full_rtv and up_vs and up_ps and over and disjoint and begin
                     and end and stats};
    std::vector<double> times;
    for(int i{}; ready and i != frames + 10; ++i)
      {
      g.ctx->Begin(disjoint);
      g.ctx->End(begin);
      // the volume: the depth copied, the half target cleared and marched into
      g.ctx->CopyResource(depth_copy, depth_src);
      float const clear[4]{};
      g.ctx->ClearRenderTargetView(half_rtv, clear);
      set_scene(g, s, full_w, full_h, 2.f);
      g.ctx->OMSetRenderTargets(1, &half_rtv, nullptr);
      D3D11_VIEWPORT const half_port{0.f, 0.f, static_cast<float>(half_w), static_cast<float>(half_h), 0.f, 1.f};
      g.ctx->RSSetViewports(1, &half_port);
      g.ctx->PSSetShaderResources(0, 1, &depth_view);
      g.ctx->Begin(stats);
      g.ctx->DrawIndexed(g.index_count, 0, 0);
      g.ctx->End(stats);
      // then over the picture: one triangle from the vertex's number
      g.ctx->OMSetRenderTargets(1, &full_rtv, nullptr);
      D3D11_VIEWPORT const full_port{0.f, 0.f, static_cast<float>(full_w), static_cast<float>(full_h), 0.f, 1.f};
      g.ctx->RSSetViewports(1, &full_port);
      g.ctx->IASetInputLayout(nullptr);
      g.ctx->VSSetShader(up_vs, nullptr, 0);
      g.ctx->PSSetShader(up_ps, nullptr, 0);
      g.ctx->PSSetShaderResources(1, 1, &half_view);
      g.ctx->OMSetBlendState(over, nullptr, 0xffffffffu);
      g.ctx->Draw(3, 0);
      ID3D11ShaderResourceView * const none[2]{};
      g.ctx->PSSetShaderResources(0, 2, none);
      g.ctx->End(end);
      g.ctx->End(disjoint);
      D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj{};
      UINT64 a{}, b{};
      D3D11_QUERY_DATA_PIPELINE_STATISTICS ps{};
      while(g.ctx->GetData(disjoint, &dj, sizeof dj, 0) != S_OK)
        Sleep(0);
      while(g.ctx->GetData(begin, &a, sizeof a, 0) != S_OK)
        Sleep(0);
      while(g.ctx->GetData(end, &b, sizeof b, 0) != S_OK)
        Sleep(0);
      while(g.ctx->GetData(stats, &ps, sizeof ps, 0) != S_OK)
        Sleep(0);
      if(i >= 10 and not dj.Disjoint and dj.Frequency and b >= a)
        {
        times.push_back(static_cast<double>(b - a) * 1000. / static_cast<double>(dj.Frequency));
        result.megapixels = static_cast<double>(ps.PSInvocations) / 1e6;
        }
      }
    if(not times.empty())
      {
      std::sort(times.begin(), times.end());
      result.median_ms = times[times.size() / 2u];
      result.min_ms = times.front();
      }
    for(IUnknown * u: std::initializer_list<IUnknown *>{stats, end, begin, disjoint, over, up_ps, up_vs, full_rtv, half_rtv, half_view,
                                                         depth_view, full, half, depth_copy, depth_src})
      if(u)
        u->Release();
    return result;
    }

  auto widen(std::string const & s) -> std::wstring { return std::wstring(s.begin(), s.end()); }

  ///\brief W4: the scene drawn into a picture of w x h as the game draws it: at full size, or (`half`) the volume into a
  /// cleared target of half the size laid over the picture by clouds_up.hlsl, as hooks.cc draw_volume and bench above do;
  /// `depth` the picture's depth (reversed, w x h; empty: nothing in front). Premultiplied colour and cover, w x h x 4
  auto draw_sized(gpu_t const & g, scene_t const & s, UINT w, UINT h, bool half, std::vector<float> const & depth = {}) -> std::vector<float>
    {
    std::vector<float> out(std::size_t{w} * h * 4u, 0.f);
    auto const texture{[&](UINT tw, UINT th, DXGI_FORMAT f, UINT bind, void const * data = nullptr, UINT pitch = 0u, D3D11_USAGE usage = D3D11_USAGE_DEFAULT,
                           UINT cpu = 0u) -> ID3D11Texture2D *
                         {
                           D3D11_TEXTURE2D_DESC d{};
                           d.Width = tw;
                           d.Height = th;
                           d.MipLevels = d.ArraySize = 1;
                           d.Format = f;
                           d.SampleDesc.Count = 1;
                           d.BindFlags = bind;
                           d.Usage = usage;
                           d.CPUAccessFlags = cpu;
                           D3D11_SUBRESOURCE_DATA init{data, pitch, 0};
                           ID3D11Texture2D * tex{};
                           g.device->CreateTexture2D(&d, data ? &init : nullptr, &tex);
                           return tex;
                         }};
    std::vector<float> const zero(depth.empty() ? std::size_t{w} * h : 0u, 0.f);
    ID3D11Texture2D * const depth_tex{texture(w, h, DXGI_FORMAT_R32_FLOAT, D3D11_BIND_SHADER_RESOURCE, depth.empty() ? zero.data() : depth.data(),
                                              w * 4u)};
    ID3D11Texture2D * const full{texture(w, h, DXGI_FORMAT_R32G32B32A32_FLOAT, D3D11_BIND_RENDER_TARGET)};
    ID3D11Texture2D * const staging{texture(w, h, DXGI_FORMAT_R32G32B32A32_FLOAT, 0u, nullptr, 0u, D3D11_USAGE_STAGING, D3D11_CPU_ACCESS_READ)};
    ID3D11Texture2D * const half_tex{half ? texture(w / 2u, h / 2u, DXGI_FORMAT_R16G16B16A16_FLOAT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE)
                                       : nullptr};
    ID3D11ShaderResourceView * depth_view{};
    ID3D11RenderTargetView * full_rtv{};
    ID3D11ShaderResourceView * half_view_w4{};
    ID3D11RenderTargetView * half_rtv_w4{};
    ID3D11VertexShader * up_vs{};
    ID3D11PixelShader * up_ps{};
    ID3D11BlendState * over{};
    if(depth_tex)
      g.device->CreateShaderResourceView(depth_tex, nullptr, &depth_view);
    if(full)
      g.device->CreateRenderTargetView(full, nullptr, &full_rtv);
    if(half_tex)
      {
      g.device->CreateShaderResourceView(half_tex, nullptr, &half_view_w4);
      g.device->CreateRenderTargetView(half_tex, nullptr, &half_rtv_w4);
      }
    if(half)
      {
      g.device->CreateVertexShader(g_clouds_up_vs, sizeof g_clouds_up_vs, nullptr, &up_vs);
      g.device->CreatePixelShader(g_clouds_up_ps, sizeof g_clouds_up_ps, nullptr, &up_ps);
      D3D11_BLEND_DESC blend{};
      blend.RenderTarget[0].BlendEnable = TRUE;
      blend.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
      blend.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
      blend.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
      blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
      blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
      blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
      blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
      g.device->CreateBlendState(&blend, &over);
      }
    bool const ready{depth_view and full_rtv and staging and (not half or (half_rtv_w4 and half_view_w4 and up_vs and up_ps and over))};
    if(ready)
      {
      float const clear[4]{};
      g.ctx->ClearRenderTargetView(full_rtv, clear);
      set_scene(g, s, w, h, half ? 2.f : 1.f);
      g.ctx->PSSetShaderResources(0, 1, &depth_view);
      if(half)
        {
        g.ctx->ClearRenderTargetView(half_rtv_w4, clear);
        g.ctx->OMSetRenderTargets(1, &half_rtv_w4, nullptr);
        D3D11_VIEWPORT const port{0.f, 0.f, static_cast<float>(w / 2u), static_cast<float>(h / 2u), 0.f, 1.f};
        g.ctx->RSSetViewports(1, &port);
        g.ctx->DrawIndexed(g.index_count, 0, 0);
        g.ctx->OMSetRenderTargets(1, &full_rtv, nullptr);
        D3D11_VIEWPORT const full_port{0.f, 0.f, static_cast<float>(w), static_cast<float>(h), 0.f, 1.f};
        g.ctx->RSSetViewports(1, &full_port);
        g.ctx->IASetInputLayout(nullptr);
        g.ctx->VSSetShader(up_vs, nullptr, 0);
        g.ctx->PSSetShader(up_ps, nullptr, 0);
        g.ctx->PSSetShaderResources(1, 1, &half_view_w4);
        g.ctx->OMSetBlendState(over, nullptr, 0xffffffffu);
        g.ctx->Draw(3, 0);
        }
      else
        {
        g.ctx->OMSetRenderTargets(1, &full_rtv, nullptr);
        D3D11_VIEWPORT const port{0.f, 0.f, static_cast<float>(w), static_cast<float>(h), 0.f, 1.f};
        g.ctx->RSSetViewports(1, &port);
        g.ctx->DrawIndexed(g.index_count, 0, 0);
        }
      ID3D11ShaderResourceView * const none[2]{};
      g.ctx->PSSetShaderResources(0, 2, none);
      g.ctx->OMSetRenderTargets(0, nullptr, nullptr);
      g.ctx->OMSetBlendState(nullptr, nullptr, 0xffffffffu);
      g.ctx->CopyResource(staging, full);
      D3D11_MAPPED_SUBRESOURCE m{};
      if(SUCCEEDED(g.ctx->Map(staging, 0, D3D11_MAP_READ, 0, &m)))
        {
        for(UINT y{}; y != h; ++y)
          std::memcpy(out.data() + std::size_t{y} * w * 4u, static_cast<std::uint8_t const *>(m.pData) + std::size_t{y} * m.RowPitch, w * 16u);
        g.ctx->Unmap(staging, 0);
        }
      }
    for(IUnknown * u: std::initializer_list<IUnknown *>{over, up_ps, up_vs, half_rtv_w4, half_view_w4, full_rtv, depth_view, half_tex, staging, full, depth_tex})
      if(u)
        u->Release();
    return out;
    }

  ///\brief W4: flat ground `below_m` under the eye of `s` (the camera as set_scene makes it, the planet's curve left out
  /// over the few tens of km it is looked at), in a picture w x h: each pixel's reversed depth (1 / the distance along the
  /// view; 0 sky), its distance along its ray (metres, 0 sky) and its square of a 250 m checkerboard (1 or 2; 0 sky)
  struct ground_t
    {
    std::vector<float> depth;
    std::vector<float> metres;
    std::vector<std::uint8_t> square;
    };

  auto make_ground(scene_t const & s, UINT w, UINT h, float below_m, float ridge_m = 0.f) -> ground_t
    {
    ground_t n{};
    n.depth.assign(std::size_t{w} * h, 0.f);
    n.metres.assign(std::size_t{w} * h, 0.f);
    n.square.assign(std::size_t{w} * h, 0u);
    float const r{s.radius};
    vec_t const eye{s.eye * r};
    vec_t const forward{normalized(s.look * r - eye)};
    vec_t const up_hint{normalized(s.eye)};
    vec_t const right{normalized(cross(up_hint, forward))};
    vec_t const up{cross(forward, right)};
    float const sy{1.f / std::tan(0.5f * 1.0471976f)};
    float const sx{sy * static_cast<float>(h) / static_cast<float>(w)};
    vec_t const level{normalized(forward - up_hint * dot(forward, up_hint))};
    vec_t const side{cross(up_hint, level)};
    for(UINT y{}; y != h; ++y)
      for(UINT x{}; x != w; ++x)
        {
        float const a{((static_cast<float>(x) + 0.5f) / static_cast<float>(w) * 2.f - 1.f) / sx};
        float const b{(1.f - (static_cast<float>(y) + 0.5f) / static_cast<float>(h) * 2.f) / sy};
        vec_t const d{forward + right * a + up * b};  // one metre along the view a step
        float const down{dot(d, up_hint)};
        auto const cell{[](float v) { return static_cast<long long>(std::floor(v / 250.f)); }};
        std::size_t const i{std::size_t{y} * w + x};
        // a ridge `ridge_m` ahead, 800 m high over the ground, standing across the level way (terrain at that distance)
        float const ahead{dot(d, level)};
        if(ridge_m > 0.f and ahead > 0.f)
          {
          float const t{ridge_m / ahead};
          vec_t const at{d * t};
          float const over{dot(at, up_hint) + below_m};
          if(over >= 0.f and over <= 800.f)
            {
            n.depth[i] = 1.f / t;
            n.metres[i] = t * std::sqrt(dot(d, d));
            n.square[i] = ((cell(dot(at, side)) + cell(over)) & 1) != 0 ? 2u : 1u;
            continue;
            }
          }
        if(down >= 0.f)
          continue;
        float const t{below_m / -down};
        vec_t const at{d * t};
        n.depth[i] = 1.f / t;
        n.metres[i] = t * std::sqrt(dot(d, d));
        n.square[i] = ((cell(dot(at, level)) + cell(dot(at, side))) & 1) != 0 ? 2u : 1u;
        }
    return n;
    }

  ///\brief W4: a picture shown over what stands behind it: the ground's squares lit by day (dark and light, the terrain's
  /// contrast; times `ground_light`, at night less) and a day's sky (`sky`; false: black, as from orbit or at night)
  auto over_ground(std::vector<float> const & p, ground_t const & ground, bool sky, float ground_light = 1.f) -> std::vector<float>
    {
    std::vector<float> shown{p};
    for(std::size_t i{}; i != p.size() / 4u; ++i)
      {
      std::uint8_t const q{ground.square.empty() ? std::uint8_t{0u} : ground.square[i]};
      float const behind[3]{q == 0u ? (sky ? 0.20f : 0.f) : q == 1u ? 0.05f : 0.16f, q == 0u ? (sky ? 0.26f : 0.f) : q == 1u ? 0.06f : 0.18f,
                            q == 0u ? (sky ? 0.36f : 0.f) : q == 1u ? 0.04f : 0.12f};
      for(std::size_t k{}; k != 3u; ++k)
        shown[i * 4u + k] += (1.f - p[i * 4u + 3u]) * behind[k] * (q == 0u ? 1.f : ground_light);
      }
    return shown;
    }

  ///\brief W4: the ground's contrast seen from `from_m` to `to_m` along the ray: the mean light (r + g + b) of the light
  /// squares less the dark ones' in the picture `shown` (over_ground's)
  auto ground_contrast(std::vector<float> const & shown, ground_t const & ground, float from_m, float to_m) -> double
    {
    double light[3]{}, count[3]{};
    for(std::size_t i{}; i != ground.metres.size(); ++i)
      if(ground.square[i] != 0u and ground.metres[i] >= from_m and ground.metres[i] <= to_m)
        {
        light[ground.square[i]] += shown[i * 4u] + shown[i * 4u + 1u] + shown[i * 4u + 2u];
        count[ground.square[i]] += 1.;
        }
    if(count[1] < 1. or count[2] < 1.)
      return 0.;
    return light[2] / count[2] - light[1] / count[1];
    }

  ///\brief W4: a picture of any size as 8 bits a channel (to_rgb8's way)
  auto to_rgb8_any(std::vector<float> const & p, float show) -> std::vector<std::uint8_t>
    {
    std::vector<std::uint8_t> out(p.size() / 4u * 3u);
    for(std::size_t i{}, o{}; i != p.size(); i += 4u, o += 3u)
      for(std::size_t k{}; k != 3u; ++k)
        out[o + k] = static_cast<std::uint8_t>(std::lround(std::min(std::sqrt(std::max(p[i + k] * show, 0.f)), 1.f) * 255.f));
    return out;
    }

  ///\brief W4: the mean cover and light (r + g + b) over the rows `from_row`..`to_row` of a w-wide picture
  auto measure_rows(std::vector<float> const & p, UINT w, UINT from_row, UINT to_row) -> measure_t
    {
    measure_t m{};
    double n{};
    for(UINT y{from_row}; y < to_row; ++y)
      for(UINT x{}; x != w; ++x)
        {
        std::size_t const i{(std::size_t{y} * w + x) * 4u};
        m.cover += p[i + 3u];
        m.light += p[i] + p[i + 1u] + p[i + 2u];
        n += 1.;
        }
    if(n > 0.)
      {
      m.cover /= n;
      m.light /= n;
      }
    return m;
    }
  }  // namespace

auto main(int argc, char ** argv) -> int
  {
  std::vector<std::string> plain;
  bool update{};
  std::string shaders;
  UINT bench_w{}, bench_h{};
  for(int i{1}; i < argc; ++i)
    {
    std::string const a{argv[i]};
    if(a == "--update")
      update = true;
    else if(a == "--shaders" and i + 1 < argc)
      shaders = argv[++i];
    else if(a == "--bench" and i + 2 < argc)
      {
      bench_w = static_cast<UINT>(std::atoi(argv[++i]));
      bench_h = static_cast<UINT>(std::atoi(argv[++i]));
      }
    else
      plain.push_back(a);
    }
  if(plain.empty())
    {
    std::printf("usage: render_test.exe <out dir> [<reference dir>] [--update] [--shaders <dir>]\n");
    return 2;
    }
  std::string const out_dir{plain[0]};
  std::string const reference_dir{plain.size() > 1u ? plain[1] : ""};
  CreateDirectoryA(out_dir.c_str(), nullptr);
  gpu_t const g{make_gpu(shaders)};
  check(g.device and g.vs and g.ps and g.layout and g.rtv and g.staging and g.depth and g.noise, "render: the device, the shaders and the targets made");
  if(failures)
    return 1;
  // W2: the buffer clouds_values fills is the size clouds3d.hlsl declares (132 floats, whole rows of four)
  check(cbuffer_bytes(g_clouds3d_ps, sizeof g_clouds3d_ps, "clouds") == clouds_value_count * sizeof(float)
          and cbuffer_bytes(g_clouds3d_vs, sizeof g_clouds3d_vs, "clouds") == clouds_value_count * sizeof(float),
        std::format("render: clouds3d.hlsl's cbuffer `clouds` is clouds_value_count ({}) floats", clouds_value_count).c_str());

  if(bench_w and bench_h)
    {
    // tools/bench.sh: the scenes of the two planets the game's numbers are taken at (Sjona's, 2026-11-18), by day from
    // orbit, by night (the aurora at K 7), inside the layer by day; the game's picture's size
    struct planet_t
      {
      char const * name;
      atmosphere_kind_e kind;
      float radius;
      };
    IDXGIDevice * dxgi{};
    IDXGIAdapter * adapter{};
    DXGI_ADAPTER_DESC desc{};
    if(SUCCEEDED(g.device->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void **>(&dxgi))) and dxgi
       and SUCCEEDED(dxgi->GetAdapter(&adapter)) and adapter)
      adapter->GetDesc(&desc);
    std::printf("bench gpu: card %ls (vendor %04X device %04X)\n", desc.Description, desc.VendorId, desc.DeviceId);
    if(adapter)
      adapter->Release();
    if(dxgi)
      dxgi->Release();
    planet_t const planets[]{{"IY-B_c16-6_1_co2", atmosphere_kind_e::carbon_dioxide, 3687046.f},
                             {"PW-D_b32-6_2_argon", atmosphere_kind_e::argon, 2329626.f}};
    for(planet_t const & p: planets)
      {
      atmosphere_clouds_t const c{atmosphere_clouds(p.kind, 1.f)};
      float const inside_h{1.f + 0.5f * (c.bottom + c.top)};
      // inside the aurora (the game's 2026-11-18 scene): by night at 63 degrees, where the oval lies at K 7, halfway up
      // its curtains (the layer towering on a planet with storms), looking along the ground towards the pole
      aurora_height_t const band{aurora_height(p.kind, p.radius, 2.f)};
      float const up{1.f + 0.5f * (band.floor + band.ceiling)};
      float const lat{63.f * 0.017453293f};
      vec_t const in_aurora{-std::cos(lat) * up, std::sin(lat) * up, 0.f};
      vec_t const ahead{-std::cos(lat) * up + 0.3f * std::sin(lat), std::sin(lat) * up + 0.3f * std::cos(lat), 0.f};
      float const ground{1.f + 2.f / p.radius};
      scene_t const scenes[]{
        {.name = "orbit_day_2R", .kind = p.kind, .radius = p.radius, .eye = {2.f, 0.3f, 0.2f}, .look = {0.f, 0.f, 0.f}, .activity = 7.f},
        {.name = "orbit_night_2R_k7", .kind = p.kind, .radius = p.radius, .eye = {-1.7f, 1.0f, 0.2f}, .look = {0.f, 0.2f, 0.f}, .activity = 7.f},
        {.name = "inside_day", .kind = p.kind, .radius = p.radius, .eye = {inside_h, 0.f, 0.f}, .look = {inside_h, 0.05f, 0.3f}, .activity = 7.f},
        {.name = "orbit_day_2R_no_aurora", .kind = p.kind, .radius = p.radius, .eye = {2.f, 0.3f, 0.2f}, .look = {0.f, 0.f, 0.f}, .aurora = false},
        {.name = "orbit_night_2R_no_aurora", .kind = p.kind, .radius = p.radius, .eye = {-1.7f, 1.0f, 0.2f}, .look = {0.f, 0.2f, 0.f}, .aurora = false},
        {.name = "inside_aurora_k7", .kind = p.kind, .radius = p.radius, .eye = in_aurora, .look = ahead, .activity = 7.f, .field = 1.f},
        {.name = "inside_aurora_no_aurora", .kind = p.kind, .radius = p.radius, .eye = in_aurora, .look = ahead, .aurora = false},
        // W2: on the ground under an overcast, looking a little up (as the render test's ground pictures): nothing falling
        // and no fog, then rain (precipitation 3), the fog (0.5, 300 m), both
        {.name = "ground_off", .kind = p.kind, .radius = p.radius, .eye = {ground, 0.f, 0.f}, .look = {ground + 0.2f / p.radius, 0.f, 1.f / p.radius},
         .activity = 3.f, .field = 1.f, .snow = true, .precipitation = 1u, .intensity = 2.f, .weather = 2.f},
        {.name = "ground_rain", .kind = p.kind, .radius = p.radius, .eye = {ground, 0.f, 0.f}, .look = {ground + 0.2f / p.radius, 0.f, 1.f / p.radius},
         .activity = 3.f, .field = 1.f, .snow = true, .precipitation = 3u, .intensity = 2.f, .weather = 2.f},
        {.name = "ground_fog", .kind = p.kind, .radius = p.radius, .eye = {ground, 0.f, 0.f}, .look = {ground + 0.2f / p.radius, 0.f, 1.f / p.radius},
         .activity = 3.f, .field = 1.f, .snow = true, .precipitation = 1u, .intensity = 2.f, .weather = 2.f, .fog = 0.5f},
        {.name = "ground_rain_fog", .kind = p.kind, .radius = p.radius, .eye = {ground, 0.f, 0.f},
         .look = {ground + 0.2f / p.radius, 0.f, 1.f / p.radius}, .activity = 3.f, .field = 1.f, .snow = true, .precipitation = 3u,
         .intensity = 2.f, .weather = 2.f, .fog = 0.5f},
        // W3: the dust (0.8) on the same ground; lightning 3 on it and lightning 1 from orbit by day, each at a time a
        // flash is live (the light worked out only then); everything: rain, fog, dust and lightning 3
        {.name = "ground_dust", .kind = p.kind, .radius = p.radius, .eye = {ground, 0.f, 0.f}, .look = {ground + 0.2f / p.radius, 0.f, 1.f / p.radius},
         .activity = 3.f, .field = 1.f, .snow = true, .precipitation = 1u, .intensity = 2.f, .weather = 2.f, .dust = 0.8f},
        {.name = "ground_lightning", .kind = p.kind, .radius = p.radius, .eye = {ground, 0.f, 0.f},
         .look = {ground + 0.2f / p.radius, 0.f, 1.f / p.radius}, .activity = 3.f, .field = 1.f, .snow = true, .precipitation = 1u,
         .intensity = 2.f, .weather = 2.f, .lightning = 3u},
        {.name = "orbit_day_2R_lightning", .kind = p.kind, .radius = p.radius, .eye = {2.f, 0.3f, 0.2f}, .look = {0.f, 0.f, 0.f}, .activity = 7.f,
         .lightning = 1u},
        {.name = "ground_everything", .kind = p.kind, .radius = p.radius, .eye = {ground, 0.f, 0.f},
         .look = {ground + 0.2f / p.radius, 0.f, 1.f / p.radius}, .activity = 3.f, .field = 1.f, .snow = true, .precipitation = 3u,
         .intensity = 2.f, .weather = 2.f, .fog = 0.5f, .lightning = 3u, .dust = 0.8f},
        // W4: the storm deck (storm 1) on the same ground; with rain (its streaks and shafts); with lightning 3 at a time a
        // bolt is live (its first strike); from orbit by day
        {.name = "ground_storm", .kind = p.kind, .radius = p.radius, .eye = {ground, 0.f, 0.f}, .look = {ground + 0.2f / p.radius, 0.f, 1.f / p.radius},
         .activity = 3.f, .field = 1.f, .snow = true, .precipitation = 1u, .intensity = 2.f, .weather = 2.f, .storm = 1.f},
        {.name = "ground_storm_rain", .kind = p.kind, .radius = p.radius, .eye = {ground, 0.f, 0.f},
         .look = {ground + 0.2f / p.radius, 0.f, 1.f / p.radius}, .activity = 3.f, .field = 1.f, .snow = true, .precipitation = 3u,
         .intensity = 2.f, .weather = 2.f, .storm = 1.f},
        {.name = "ground_storm_bolt", .kind = p.kind, .radius = p.radius, .eye = {ground, 0.f, 0.f},
         .look = {ground + 0.2f / p.radius, 0.f, 1.f / p.radius}, .activity = 3.f, .field = 1.f, .snow = true, .precipitation = 1u,
         .intensity = 2.f, .weather = 2.f, .lightning = 3u, .storm = 1.f},
        {.name = "orbit_day_2R_storm", .kind = p.kind, .radius = p.radius, .eye = {2.f, 0.3f, 0.2f}, .look = {0.f, 0.f, 0.f}, .activity = 7.f,
         .storm = 1.f},
      };
      for(scene_t s: scenes)
        {
        if(s.lightning != 0u)
          {
          // the first time from 1000 s on (1/60 s apart) a flash is live, as clouds_values gives it
          settings_t settings{};
          settings.lightning = s.lightning;
          clouds_planet_t planet{};
          planet.kind = s.kind;
          planet.radius = s.radius;
          planet.kind_weight = 1.f;
          planet.day_s = 30.f * 3600.f;
          planet.day_fade = 1.f;
          planet.spin = -1.f;
          for(int i{}; i != 60 * 600; ++i)
            {
            clouds_frame_t now{};
            now.seconds = 1000.f + static_cast<float>(i) / 60.f;
            now.flicker_s = now.seconds;
            std::array<float, clouds_value_count> v{};
            (void)clouds_values(settings, settings, planet, now, v);
            if(s.storm > 0.f ? v[160] > 0.3f : v[152] > 0.3f)  // W4: with the deck, a bolt live
              {
              s.seconds = now.seconds;
              break;
              }
            }
          }
        bench_t const b{bench(g, s, bench_w, bench_h, 100)};
        std::printf("bench gpu: %s %s %ux%u: median %.3f ms, min %.3f ms, %.2f M pixels in the volume pass\n", p.name, s.name.c_str(),
                    bench_w, bench_h, b.median_ms, b.min_ms, b.megapixels);
        }
      }
    // W5 criterion 2: one more draw of the open menu (the box with all its rows), as each redraw after a game's draw to the
    // back buffer costs
    menu_bench_t mb{};
    (void)draw_menu(g.device, g.ctx, bench_w, bench_h, 1u, 1, &mb);
    std::printf("bench gpu: menu redraw %ux%u: gpu median %.4f ms, cpu median %.4f ms (%d vertices, %d indices)\n", bench_w, bench_h, mb.gpu_ms,
                mb.cpu_ms, mb.vertices, mb.indices);
    return 0;
    }

  struct kind_t
    {
    atmosphere_kind_e kind;
    char const * name;
    bool snow;
    };
  kind_t const kinds[]{
    {atmosphere_kind_e::neon, "neon", false},
    {atmosphere_kind_e::ammonia, "ammonia", true},
    {atmosphere_kind_e::carbon_dioxide, "co2", false},
    {atmosphere_kind_e::argon, "argon", false},
    {atmosphere_kind_e::methane, "methane", true},
    {atmosphere_kind_e::water, "water", false},
  };
  int pictures{}, compared{}, differed{};
  auto const compare{[&](std::string const & name, std::vector<std::uint8_t> const & rgb, UINT pw, UINT ph)
                       {
                         std::string const file{name + ".png"};
                         if(not write_png(widen(out_dir + "\\" + file), rgb, pw, ph))
                           {
                           std::printf("FAIL: render: %s not written\n", file.c_str());
                           ++failures;
                           }
                         ++pictures;
                         if(reference_dir.empty())
                           return;
                         if(update)
                           {
                           write_png(widen(reference_dir + "\\" + file), rgb, pw, ph);
                           return;
                           }
                         std::vector<std::uint8_t> ref;
                         if(not read_png(widen(reference_dir + "\\" + file), ref, pw, ph))
                           {
                           std::printf("note: no reference %s\n", file.c_str());
                           return;
                           }
                         // the driver may round a little differently: a mean under 1.5 of 255 and few pixels off by more than 24
                         double sum{};
                         std::size_t off{};
                         for(std::size_t i{}; i != rgb.size(); ++i)
                           {
                           int const d{std::abs(int{rgb[i]} - int{ref[i]})};
                           sum += d;
                           if(d > 24)
                             ++off;
                           }
                         double const mean{sum / static_cast<double>(rgb.size())};
                         double const share{static_cast<double>(off) / static_cast<double>(rgb.size())};
                         ++compared;
                         bool const same{mean < 1.5 and share < 0.005};
                         if(not same)
                           ++differed;
                         std::printf("%s: render: %s like its reference (mean difference %.2f, %.2f%% of channels off by more than 24)\n",
                                     same ? "ok  " : "FAIL", file.c_str(), mean, share * 100.);
                         if(not same)
                           ++failures;
                       }};
  auto const picture{[&](scene_t const & s, std::vector<float> const & p) { compare(s.name, to_rgb8(p, s.show), width, height); }};

  for(kind_t const & k: kinds)
    {
    float const r{atmosphere_physics_table[static_cast<std::size_t>(k.kind) - 1u].radius_km * 1000.f};
    std::string const n{k.name};
    // by day from orbit: clouds on the lit disc, no aurora there
    scene_t day{.name = n + "_orbit_day", .kind = k.kind, .radius = r, .eye = {3.f, 0.9f, 0.6f}, .look = {0.f, 0.f, 0.f},
                .activity = 7.f, .field = 1.f};
    std::vector<float> const day_p{draw(g, day)};
    measure_t const day_m{measure(day_p)};
    scene_t day_no_aurora{day};
    day_no_aurora.aurora = false;
    measure_t const day_plain{measure(draw(g, day_no_aurora))};
    picture(day, day_p);
    // the next frame, 1/60 s on: nothing jumps
    scene_t next{day};
    next.seconds += 1.f / 60.f;
    double const step{mean_difference(day_p, draw(g, next))};
    // by night from orbit over the north, a storm (K 7) on a planet with a field of its own, then K 3, then none
    scene_t night{.name = n + "_orbit_night_k7", .kind = k.kind, .radius = r, .eye = {-2.2f, 1.3f, 0.3f}, .look = {0.f, 0.3f, 0.f},
                  .activity = 7.f, .field = 1.f, .show = 40.f};
    std::vector<float> const night_p{draw(g, night)};
    picture(night, night_p);
    scene_t quiet{night};
    quiet.name = n + "_orbit_night_k3";
    quiet.activity = 3.f;
    std::vector<float> const quiet_p{draw(g, quiet)};
    picture(quiet, quiet_p);
    scene_t dark{night};
    dark.aurora = false;
    measure_t const night_m{measure(night_p)}, quiet_m{measure(quiet_p)}, dark_m{measure(draw(g, dark))};
    scene_t nofield{night};
    nofield.name = n + "_orbit_night_nofield";
    nofield.field = 0.f;
    std::vector<float> const nofield_p{draw(g, nofield)};
    picture(nofield, nofield_p);
    // the limb by day, the layer edge on
    scene_t limb{.name = n + "_limb", .kind = k.kind, .radius = r, .eye = {1.25f, 0.05f, 0.f}, .look = {0.6f, 0.f, 0.8f},
                 .activity = 3.f, .field = 1.f};
    std::vector<float> const limb_p{draw(g, limb)};
    picture(limb, limb_p);
    // inside the layer by day, looking along it
    atmosphere_clouds_t const c{atmosphere_clouds(k.kind, 1.f)};
    float const inside_h{1.f + 0.5f * (c.bottom + c.top)};
    scene_t inside{.name = n + "_inside", .kind = k.kind, .radius = r, .eye = {inside_h, 0.f, 0.f}, .look = {inside_h, 0.05f, 0.3f},
                   .activity = 3.f, .field = 1.f};
    std::vector<float> const inside_p{draw(g, inside)};
    picture(inside, inside_p);
    // the weather and the storms as the day is just read (they come in over 4 s): drawn, nothing broken
    scene_t early{day};
    early.day_fade = 0.f;
    measure_t const early_m{measure(draw(g, early))};

    std::string const what{n + ": "};
    check(day_m.finite and night_m.finite and quiet_m.finite and measure(limb_p).finite and measure(inside_p).finite
            and measure(nofield_p).finite and early_m.finite,
          (what + "no NaN or infinity in any picture").c_str());
    // over the whole picture, the disc a fifth of it: a thin haze (neon) 0.001, a deck (water) 0.02 (2026-11-18)
    check(day_m.cover > 0.0005 and day_m.light > 0.0, (what + "clouds on the lit disc from orbit").c_str());
    check(std::fabs(day_m.light - day_plain.light) <= 0.05 * day_m.light + 1e-6,
          (what + "by day no aurora to speak of").c_str());
    // the aurora's light over the night side's own (the clouds' faint light there): at least three times as much
    check(night_m.light > 3.0 * dark_m.light + 1e-6, (what + "the aurora by night with a field of its own (K 7)").c_str());
    check(night_m.light > quiet_m.light, (what + "the aurora stronger at K 7 than at K 3").c_str());
    check(step < 0.02 * (day_m.light + day_m.cover) + 1e-6, (what + "the next frame differs a little only").c_str());
    std::printf("      %s cover %.4f light %.5f | night k7 %.6f k3 %.6f none %.6f | step %.6f | inside cover %.4f | limb cover %.4f\n",
                n.c_str(), day_m.cover, day_m.light, night_m.light, quiet_m.light, dark_m.light, step, measure(inside_p).cover,
                measure(limb_p).cover);

    if(k.snow)
      {
      // on the ground under the clouds, looking a little up: the crystals near the eye
      float const ground{1.f + 2.f / r};
      scene_t snow{.name = n + "_ground_snow", .kind = k.kind, .radius = r, .eye = {ground, 0.f, 0.f},
                   .look = {ground + 0.2f / r, 0.f, 1.f / r}, .activity = 3.f, .field = 1.f, .snow = true};
      std::vector<float> const snow_p{draw(g, snow)};
      picture(snow, snow_p);
      scene_t no_snow{snow};
      no_snow.snow = false;
      measure_t const snow_m{measure(snow_p)};
      check(snow_m.finite and mean_difference(snow_p, draw(g, no_snow)) > 0.0, (what + "the snow on the ground").c_str());
      }
    }
  // W2, the overrides (not physics) on the ground under the clouds, looking a little up as the snow's pictures: rain
  // under an overcast (Overcast's intensity and weather) on water, which snows nothing of its own, and the snow
  // override on carbon dioxide, which has none either
  {
    auto const on_ground{[](std::string name, atmosphere_kind_e kind, std::uint32_t precipitation) -> scene_t
                           {
                             float const r{atmosphere_physics_table[static_cast<std::size_t>(kind) - 1u].radius_km * 1000.f};
                             float const ground{1.f + 2.f / r};
                             return {.name = std::move(name), .kind = kind, .radius = r, .eye = {ground, 0.f, 0.f},
                                     .look = {ground + 0.2f / r, 0.f, 1.f / r}, .activity = 3.f, .field = 1.f, .snow = true,
                                     .precipitation = precipitation, .intensity = 2.f, .weather = 2.f};
                           }};
    scene_t const rain{on_ground("water_ground_rain_overcast", atmosphere_kind_e::water, 3u)};
    std::vector<float> const rain_p{draw(g, rain)};
    picture(rain, rain_p);
    scene_t const water_dry{on_ground("water_ground_dry", atmosphere_kind_e::water, 1u)};
    scene_t const water_physical{on_ground("water_ground_physical", atmosphere_kind_e::water, 0u)};
    scene_t const water_snow{on_ground("water_ground_snow_override", atmosphere_kind_e::water, 2u)};
    std::vector<float> const dry_p{draw(g, water_dry)};
    check(measure(rain_p).finite and mean_difference(rain_p, dry_p) > 0.0, "render: rain (precipitation 3) from the ground under an overcast");
    check(mean_difference(draw(g, water_physical), dry_p) == 0.0, "render: water physically: nothing falls, as with precipitation 1");
    check(mean_difference(rain_p, draw(g, water_snow)) > 0.0, "render: rain's streaks are not the snow's crystals");
    scene_t const co2_snow{on_ground("co2_ground_snow_override", atmosphere_kind_e::carbon_dioxide, 2u)};
    std::vector<float> const co2_snow_p{draw(g, co2_snow)};
    picture(co2_snow, co2_snow_p);
    check(measure(co2_snow_p).finite
            and mean_difference(co2_snow_p, draw(g, on_ground("co2_ground_physical", atmosphere_kind_e::carbon_dioxide, 0u))) > 0.0,
          "render: snow (precipitation 2) on carbon dioxide, which has none physically");
    // the ground fog (fog 0.5, fog_height_m 300) on the same ground, nothing falling: thick towards the horizon, thin
    // overhead; none from orbit
    scene_t fog{water_dry};
    fog.name = "water_ground_fog";
    fog.fog = 0.5f;
    std::vector<float> const fog_p{draw(g, fog)};
    picture(fog, fog_p);
    measure_t const fog_m{measure(fog_p)}, dry_m{measure(dry_p)};
    check(fog_m.finite and fog_m.cover > dry_m.cover, "render: the ground fog covers more than the clouds alone");
    float const r_water{atmosphere_physics_table[static_cast<std::size_t>(atmosphere_kind_e::water) - 1u].radius_km * 1000.f};
    scene_t orbit{.name = "water_orbit_fog", .kind = atmosphere_kind_e::water, .radius = r_water, .eye = {3.f, 0.9f, 0.6f},
                  .look = {0.f, 0.f, 0.f}, .activity = 7.f, .field = 1.f, .fog = 1.f};
    scene_t orbit_clear{orbit};
    orbit_clear.fog = 0.f;
    check(mean_difference(draw(g, orbit), draw(g, orbit_clear)) == 0.0, "render: no ground fog from orbit");
    // W3 (W2 finding 3): the same fog with a near depth, the ground under the eye and a box 200 m ahead: they fade with
    // their distance, the box far less than the sky behind it, the near ground less than the far
    {
    near_depth_t const fixture{make_near_depth(g, fog)};
    check(fixture.view != nullptr, "render: the fog's near depth made (a ground plane and a box at 200 m)");
    if(fixture.view)
      {
      scene_t fog_near{fog};
      fog_near.name = "water_ground_fog_near";
      std::vector<float> const near_p{draw(g, fog_near, fixture.view)};
      std::vector<float> const near_dry_p{draw(g, water_dry, fixture.view)};
      // the picture: the ground and the box drawn behind (grey-green, red-brown), the clouds and the fog over them
      std::vector<float> shown{near_p};
      for(std::size_t i{}; i != fixture.what.size(); ++i)
        if(fixture.what[i] != 0u)
          {
          float const behind[3]{fixture.what[i] == 1u ? 0.10f : 0.30f, fixture.what[i] == 1u ? 0.13f : 0.10f, fixture.what[i] == 1u ? 0.08f : 0.06f};
          for(std::size_t k{}; k != 3u; ++k)
            shown[i * 4u + k] += (1.f - near_p[i * 4u + 3u]) * behind[k];
          }
      picture(fog_near, shown);
      double box_near{}, box_far{}, ground_close{}, ground_far{};
      std::size_t boxes{}, closes{}, fars{};
      for(std::size_t i{}; i != fixture.what.size(); ++i)
        {
        if(fixture.what[i] == 2u)
          {
          box_near += fog_share(near_p, near_dry_p, i);
          box_far += fog_share(fog_p, dry_p, i);
          ++boxes;
          }
        else if(fixture.what[i] == 1u)
          {
          float const metres{1.f / fixture.depth[i]};
          if(metres < 20.f)
            {
            ground_close += fog_share(near_p, near_dry_p, i);
            ++closes;
            }
          else if(metres > 300.f)
            {
            ground_far += fog_share(near_p, near_dry_p, i);
            ++fars;
            }
          }
        }
      box_near /= static_cast<double>(std::max<std::size_t>(boxes, 1u));
      box_far /= static_cast<double>(std::max<std::size_t>(boxes, 1u));
      ground_close /= static_cast<double>(std::max<std::size_t>(closes, 1u));
      ground_far /= static_cast<double>(std::max<std::size_t>(fars, 1u));
      std::printf("      fog with depth: the box (%zu px) %.4f, the sky behind it %.4f; the ground under 20 m (%zu px) %.4f, past 300 m (%zu px) %.4f\n",
                  boxes, box_near, box_far, closes, ground_close, fars, ground_far);
      check(boxes > 50u and box_near > 0.0 and box_near < 0.5 * box_far,
            "render: the fog at the box 200 m away covers less than half of the fog at far depth behind it");
      check(closes > 50u and fars > 50u and ground_close < ground_far, "render: the fog over the near ground less than over the far ground");
      fixture.view->Release();
      }
    }
    // W3 (W2 finding 1): with clouds_by_kind 0 the overrides are drawn as well, over the clouds the same on every planet
    auto const plain{[](scene_t s) { s.by_kind = false; return s; }};
    std::vector<float> const plain_dry_p{draw(g, plain(water_dry))};
    check(measure(plain_dry_p).finite and measure(draw(g, plain(fog))).cover > measure(plain_dry_p).cover,
          "render: clouds_by_kind 0: the ground fog is drawn");
    check(mean_difference(draw(g, plain(rain)), plain_dry_p) > 0.0, "render: clouds_by_kind 0: the rain is drawn");
    check(mean_difference(draw(g, plain(co2_snow)), draw(g, plain(on_ground("co2_ground_dry", atmosphere_kind_e::carbon_dioxide, 1u)))) > 0.0,
          "render: clouds_by_kind 0: the forced snow is drawn");
  }
  // W3 lightning (an override, not physics): a flash under the deck at night seen from the ground, and one in a storm
  // seen from orbit over it at night; each at a time the schedule (src/lightning.h) has a flash live where it is looked at
  {
    // the values clouds_values gives the scene at `seconds` (as set_scene makes them)
    auto const values_at{[](scene_t const & s, float seconds) -> std::array<float, clouds_value_count>
                           {
                             settings_t settings{};
                             settings.clouds_physics_intensity = s.intensity;
                             settings.clouds_weather = s.weather;
                             settings.lightning = s.lightning;
                             settings.storm = s.storm;
                             clouds_planet_t planet{};
                             planet.kind = s.kind;
                             planet.radius = s.radius;
                             planet.kind_weight = 1.f;
                             planet.day_s = 30.f * 3600.f;
                             planet.day_fade = s.day_fade;
                             planet.spin = -1.f;
                             clouds_frame_t now{};
                             now.seconds = seconds;
                             now.flicker_s = seconds;
                             std::array<float, clouds_value_count> v{};
                             (void)clouds_values(settings, settings, planet, now, v);
                             return v;
                           }};
    // the first time from 1000 s on, in 1/60 s, when a flash `fits` (its place, its power now) is live
    auto const find_time{[&](scene_t const & s, auto fits) -> float
                           {
                             for(int i{}; i != 60 * 900; ++i)
                               {
                               float const seconds{1000.f + static_cast<float>(i) / 60.f};
                               std::array<float, clouds_value_count> const v{values_at(s, seconds)};
                               for(std::size_t k{}; k != 4u; ++k)
                                 if(v[152u + k] > 0.f and fits(vec_t{v[136u + k * 4u], v[137u + k * 4u], v[138u + k * 4u]}, v[152u + k], v))
                                   return seconds;
                               }
                             return -1.f;
                           }};
    float const r_ammonia{atmosphere_physics_table[static_cast<std::size_t>(atmosphere_kind_e::ammonia) - 1u].radius_km * 1000.f};
    float const ground{1.f + 2.f / r_ammonia};
    // on the ground at night under an overcast: ammonia, whose faster turn gives bands, overcast at the equator (water's
    // slow one clears its night side), looking west and up (the ground's east here is -z, its north +y)
    scene_t under{.name = "ammonia_ground_lightning_night", .kind = atmosphere_kind_e::ammonia, .radius = r_ammonia, .eye = {ground, 0.f, 0.f},
                  .look = {ground + 0.5f / r_ammonia, 0.f, 1.f / r_ammonia}, .sun = {-1.f, 0.f, 0.f}, .activity = 3.f, .field = 1.f,
                  .aurora = false, .intensity = 2.f, .weather = 2.f, .show = 2.f};
    under.lightning = 2u;
    // a flash about the eye, ahead (west: east offset under 0) within 45 degrees, seen 10..45 degrees up (a third of the
    // way up the layer, as the shader puts it), half its power or more
    under.seconds = find_time(under, [&](vec_t at, float power, auto const & v)
                              {
                                float const km{std::sqrt(dot(at, at)) * r_ammonia / 1000.f};
                                float const up_km{(v[35] + 0.3f * (v[36] - v[35])) * r_ammonia / 1000.f};
                                float const rise{std::atan2(up_km, km) * 57.29578f};
                                return dot(at, at) < 0.25f and power > 0.5f and rise > 10.f and rise < 45.f and -at.x > std::fabs(at.y);
                              });
    check(under.seconds > 0.f, "render: lightning 2: a flash about the eye ahead within 15 minutes of the schedule");
    if(under.seconds > 0.f)
      {
      std::vector<float> const under_p{draw(g, under)};
      picture(under, under_p);
      scene_t dark{under};
      dark.lightning = 0u;
      measure_t const lit_m{measure(under_p)}, dark_m{measure(draw(g, dark))};
      std::printf("      lightning under the deck at %.3f s: light %.5f (cover %.4f), without %.5f\n", static_cast<double>(under.seconds), lit_m.light, lit_m.cover,
                  dark_m.light);
      check(lit_m.finite and lit_m.light > 2.0 * dark_m.light + 1e-6, "render: lightning lights the deck from under it at night");
      scene_t after{under};
      after.seconds += 2.f;
      check(mean_difference(draw(g, after), under_p) > 0.0, "render: the flash is gone or another two seconds on");
      }
    // over a storm from orbit at night: the first kind with storms of water, methane, ammonia, carbon dioxide, argon,
    // neon (the thick decks first); a flash in its first storm, the eye 4% of the radius over it, looking a little aside
    for(atmosphere_kind_e const kind: {atmosphere_kind_e::water, atmosphere_kind_e::methane, atmosphere_kind_e::ammonia,
                                       atmosphere_kind_e::carbon_dioxide, atmosphere_kind_e::argon, atmosphere_kind_e::neon})
      {
      std::string const name{std::find_if(std::begin(kinds), std::end(kinds), [&](kind_t const & k) { return k.kind == kind; })->name};
      float const r{atmosphere_physics_table[static_cast<std::size_t>(kind) - 1u].radius_km * 1000.f};
      scene_t storm{.name = name + "_orbit_storm_lightning", .kind = kind, .radius = r, .eye = {3.f, 0.f, 0.f}, .look = {0.f, 0.f, 0.f},
                    .activity = 3.f, .field = 1.f, .aurora = false, .show = 2.f};
      storm.lightning = 1u;
      std::array<float, clouds_value_count> const v{values_at(storm, 1000.f)};
      if(v[84] < 1.f)
        continue;
      vec_t const c{v[44], v[45], v[46]};
      float const size{v[47]};
      vec_t flash_dir{};
      storm.seconds = find_time(storm, [&](vec_t at, float power, auto const &)
                                {
                                  flash_dir = at;
                                  return dot(at, at) > 0.25f and power > 0.6f and dot(at, c) > std::cos(0.5f * size);
                                });
      check(storm.seconds > 0.f, ("render: lightning 1: a flash in the storm of " + name + " within 15 minutes").c_str());
      if(storm.seconds > 0.f)
        {
        vec_t const aside{normalized(cross(flash_dir, std::fabs(flash_dir.y) < 0.9f ? vec_t{0.f, 1.f, 0.f} : vec_t{1.f, 0.f, 0.f}))};
        storm.eye = flash_dir * 1.04f;
        storm.look = flash_dir + aside * 0.01f;
        storm.sun = flash_dir * -1.f;
        std::vector<float> const storm_p{draw(g, storm)};
        picture(storm, storm_p);
        scene_t dark{storm};
        dark.lightning = 0u;
        measure_t const lit_m{measure(storm_p)}, dark_m{measure(draw(g, dark))};
        std::printf("      lightning over the storm of %s at %.3f s: light %.5f (cover %.4f), without %.5f\n", name.c_str(),
                    static_cast<double>(storm.seconds), lit_m.light, lit_m.cover, dark_m.light);
        check(lit_m.finite and lit_m.light > dark_m.light * 1.2 + 1e-6, "render: lightning in a storm seen from orbit at night");
        }
      break;
      }
  }
  // W3 dust (an override, not physics): a dust storm on carbon dioxide by day, on the ground looking along it, with the
  // fog fixture's near depth (the ground and the box 200 m ahead); it moves with the low wind
  {
    float const r{atmosphere_physics_table[static_cast<std::size_t>(atmosphere_kind_e::carbon_dioxide) - 1u].radius_km * 1000.f};
    float const ground{1.f + 2.f / r};
    scene_t dust{.name = "co2_ground_dust", .kind = atmosphere_kind_e::carbon_dioxide, .radius = r, .eye = {ground, 0.f, 0.f},
                 .look = {ground + 0.15f / r, 0.f, 1.f / r}, .activity = 3.f, .field = 1.f};
    dust.dust = 0.8f;
    near_depth_t const fixture{make_near_depth(g, dust)};
    std::vector<float> const dust_p{draw(g, dust, fixture.view)};
    std::vector<float> shown{dust_p};
    for(std::size_t i{}; i != fixture.what.size(); ++i)
      if(fixture.what[i] != 0u)
        {
        float const behind[3]{fixture.what[i] == 1u ? 0.10f : 0.30f, fixture.what[i] == 1u ? 0.13f : 0.10f, fixture.what[i] == 1u ? 0.08f : 0.06f};
        for(std::size_t k{}; k != 3u; ++k)
          shown[i * 4u + k] += (1.f - dust_p[i * 4u + 3u]) * behind[k];
        }
    picture(dust, shown);
    scene_t clear{dust};
    clear.dust = 0.f;
    scene_t later{dust};
    later.seconds += 120.f;
    measure_t const dust_m{measure(dust_p)}, clear_m{measure(draw(g, clear, fixture.view))};
    std::printf("      dust: cover %.4f, without %.4f\n", dust_m.cover, clear_m.cover);
    check(dust_m.finite and dust_m.cover > clear_m.cover + 0.05, "render: the dust (0.8) covers the ground's view");
    check(mean_difference(draw(g, later, fixture.view), dust_p) > 0.0, "render: the dust moves with the wind (two minutes on)");
    scene_t fog_too{dust};
    fog_too.fog = 0.3f;
    check(mean_difference(draw(g, fog_too, fixture.view), dust_p) > 0.0, "render: the dust and the fog together");
    scene_t plain{dust};
    plain.by_kind = false;
    check(measure(draw(g, plain, fixture.view)).cover > clear_m.cover, "render: clouds_by_kind 0: the dust is drawn");
    if(fixture.view)
      fixture.view->Release();
  }
  // W4: pictures the game's size (1920x1080), at full size and (half) as the game draws them at half size; the ground and a
  // ridge 10 km ahead behind them, under a day's sky (from orbit: black)
  constexpr UINT big_w{1920u}, big_h{1080u};
  auto const big_picture{[&](std::string const & name, std::vector<float> const & shown, float show)
                           { compare(name, to_rgb8_any(shown, show), big_w, big_h); }};
  float const r_so2{2892152.f};  // the SulphurDioxide planet of Graham's first flight (edworld.log, 2026-12-04)
  float const r_co2{atmosphere_physics_table[static_cast<std::size_t>(atmosphere_kind_e::carbon_dioxide) - 1u].radius_km * 1000.f};
  // over the ground under the eye by `height_m`, looking along it and a little down (on the ground: a little up), the
  // star high in the morning; the clouds as Storm sets them (intensity 2, weather 2, cyclones), the deck by `storm`
  auto const low_scene{[](std::string name, atmosphere_kind_e kind, float r, float height_m, float storm) -> scene_t
                         {
                           float const e{1.f + height_m / r};
                           float const tilt{height_m < 10.f ? 0.05f : -0.1f};
                           return {.name = std::move(name), .kind = kind, .radius = r, .eye = {e, 0.f, 0.f}, .look = {e + tilt / r, 0.f, 1.f / r},
                                   .sun = {1.f, 0.25f, -0.6f}, .activity = 3.f, .field = 1.f, .aurora = false, .intensity = 2.f, .weather = 2.f,
                                   .storm = storm};
                         }};
  // W4 criterion 1: the storm deck (storm 1) by day on sulphur dioxide (a haze by its kind) and carbon dioxide: from orbit
  // over the lit side, from the air under the deck (1.2 km: the deck's floor is 1.75 km) and from 3 km (inside the deck:
  // the plan's "from 3 km under the deck" and its 1.5-2 km floor disagree)
  for(auto const & [kind, r, n]: {std::tuple{atmosphere_kind_e::sulphur_dioxide, r_so2, std::string{"so2"}},
                                  std::tuple{atmosphere_kind_e::carbon_dioxide, r_co2, std::string{"co2"}}})
    {
    scene_t orbit{.name = n + "_storm_orbit_day", .kind = kind, .radius = r, .eye = {1.6f, 0.5f, 0.4f}, .look = {0.f, 0.f, 0.f},
                  .sun = {1.f, 0.25f, -0.2f}, .activity = 3.f, .field = 1.f, .aurora = false, .intensity = 2.f, .weather = 2.f, .storm = 1.f};
    scene_t orbit_off{orbit};
    orbit_off.storm = 0.f;
    std::vector<float> const orbit_p{draw_sized(g, orbit, big_w, big_h, false)};
    big_picture(orbit.name, orbit_p, 1.f);
    measure_t const orbit_m{measure(orbit_p)}, orbit_off_m{measure(draw_sized(g, orbit_off, big_w, big_h, false))};
    std::printf("      %s storm deck from orbit: cover %.4f, without %.4f\n", n.c_str(), orbit_m.cover, orbit_off_m.cover);
    check(orbit_m.finite and orbit_m.cover > 1.5 * orbit_off_m.cover, (n + ": the storm deck from orbit covers far more of the disc").c_str());
    for(float const height_m: {1200.f, 3000.f})
      {
      scene_t air{low_scene(n + (height_m < 2000.f ? "_storm_air_day" : "_storm_3km_day"), kind, r, height_m, 1.f)};
      scene_t air_off{air};
      air_off.storm = 0.f;
      ground_t const ground{make_ground(air, big_w, big_h, height_m, 10000.f)};
      std::vector<float> const air_p{draw_sized(g, air, big_w, big_h, false, ground.depth)};
      std::vector<float> const off_p{draw_sized(g, air_off, big_w, big_h, false, ground.depth)};
      big_picture(air.name, over_ground(air_p, ground, true), 1.f);
      // the sky's part of the picture: the top third
      measure_t const sky_m{measure_rows(air_p, big_w, 0u, big_h / 3u)}, sky_off_m{measure_rows(off_p, big_w, 0u, big_h / 3u)};
      double const shade{sky_m.light / std::max(sky_m.cover, 1e-6)}, shade_off{sky_off_m.light / std::max(sky_off_m.cover, 1e-6)};
      std::printf("      %s storm deck from %.0f m: sky cover %.4f (without %.4f), light per cover %.4f (without %.4f)\n", n.c_str(),
                  static_cast<double>(height_m), sky_m.cover, sky_off_m.cover, shade, shade_off);
      check(measure(air_p).finite, (n + ": the storm deck from " + std::to_string(static_cast<int>(height_m)) + " m: no NaN").c_str());
      if(height_m < 2000.f)
        {
        check(sky_m.cover > 0.85 and sky_m.cover > sky_off_m.cover, (n + ": under the storm deck the sky is overcast (cover over 0.85)").c_str());
        check(shade < 0.6 * shade_off, (n + ": under the storm deck its base is dark: under 0.6 of the light the layer has without it").c_str());
        // W4 criterion 4: not fog: the ridge 10 km ahead keeps its squares' contrast
        double const kept{ground_contrast(over_ground(air_p, ground, true), ground, 9000.f, 11000.f)
                          / ground_contrast(over_ground(std::vector<float>(air_p.size(), 0.f), ground, true), ground, 9000.f, 11000.f)};
        std::printf("      %s storm deck from %.0f m: the ridge 10 km ahead keeps %.2f of its contrast\n", n.c_str(), static_cast<double>(height_m), kept);
        check(kept > 0.5, (n + ": under the storm deck (fog 0) the ground 10 km away keeps over half its contrast").c_str());
        }
      }
    }
  // W4 criterion 2: rain you can see from a cockpit, on sulphur dioxide by day under the Thunderstorm preset's deck (storm
  // 1, intensity 2, cyclones, rain; its lightning left out here, criterion 3; its fog 0, criterion 4): from the ground and
  // from the air under the deck (1.2 km), at full size and at half size (the volume drawn into a half target and laid over
  // the picture by clouds_up.hlsl, as the game does). Streaks: the pixels the rain lights by more than a step of 0.02 of
  // the light; shafts: runs of 20 and more columns where the rain covers the ground beyond 2 km by 0.12 more than the
  // rows' least
  struct shaft_count_t
    {
    int streak_pixels{};
    int shafts{};
    };
  auto const rain_seen{[&](std::vector<float> const & on, std::vector<float> const & off, ground_t const & ground) -> shaft_count_t
                         {
                           shaft_count_t c{};
                           // a streak: the light the rain adds standing 0.02 over its mean 4 pixels to the left and right (the haze
                           // and the shafts are smooth across)
                           auto const lit{[&](std::size_t i) -> float
                                            { return (on[i * 4u] + on[i * 4u + 1u] + on[i * 4u + 2u]) - (off[i * 4u] + off[i * 4u + 1u] + off[i * 4u + 2u]); }};
                           for(UINT y{}; y != big_h; ++y)
                             for(UINT x{4u}; x + 4u < big_w; ++x)
                               {
                               std::size_t const i{std::size_t{y} * big_w + x};
                               if(lit(i) - 0.5f * (lit(i - 4u) + lit(i + 4u)) > 0.02f)
                                 ++c.streak_pixels;
                               }
                           // each column's cover added by the rain over the ground and the ridge 2..40 km away
                           std::vector<double> column(big_w, 0.), count(big_w, 0.);
                           for(UINT y{}; y != big_h; ++y)
                             for(UINT x{}; x != big_w; ++x)
                               {
                               std::size_t const i{std::size_t{y} * big_w + x};
                               if(ground.metres[i] < 2000.f or ground.metres[i] > 40000.f)
                                 continue;
                               column[x] += on[i * 4u + 3u] - off[i * 4u + 3u];
                               count[x] += 1.;
                               }
                           double least{1e9};
                           for(UINT x{}; x != big_w; ++x)
                             {
                             column[x] = count[x] > 0. ? column[x] / count[x] : 0.;
                             least = std::min(least, column[x]);
                             }
                           int run{};
                           for(UINT x{}; x != big_w; ++x)
                             {
                             if(column[x] > least + 0.12)
                               ++run;
                             else
                               {
                               if(run >= 20)
                                 ++c.shafts;
                               run = 0;
                               }
                             }
                           if(run >= 20)
                             ++c.shafts;
                           return c;
                         }};
  // W5 criterion 5: the streaks' shape. Width: each row's peaks of the light the rain adds (over its least 6 pixels to the
  // left and right by 0.03 and more), the full width at half that height, the crossings between pixels interpolated
  // (a peak whose half height is not reached within 5 pixels left out: not a streak but the edge of something wide).
  // Length: the streak pixels (as rain_seen counts them) joined to their neighbours (8 ways) into streaks, each streak's
  // height in rows, weighted by its pixels (the streak a streak pixel belongs to; a streak off the screen's middle leans
  // a little); `short_share` the streak pixels in streaks under 3 widths high (round specks). Colour:
  // the mean light the streaks add over their pixels, above the light the rain adds 4 pixels to their left and right (its
  // haze), red, green, blue
  struct streak_shape_t
    {
    double width{}, length{}, short_share{};
    int peaks{};
    double added[3]{};
    };
  auto const streak_shape{[&](std::vector<float> const & on, std::vector<float> const & off) -> streak_shape_t
                            {
                              streak_shape_t r{};
                              auto const lit{[&](std::size_t i) -> float
                                               { return (on[i * 4u] + on[i * 4u + 1u] + on[i * 4u + 2u]) - (off[i * 4u] + off[i * 4u + 1u] + off[i * 4u + 2u]); }};
                              double widths{};
                              for(UINT y{}; y != big_h; ++y)
                                for(UINT x{7u}; x + 7u < big_w; ++x)
                                  {
                                  std::size_t const i{std::size_t{y} * big_w + x};
                                  float const v{lit(i)};
                                  if(v <= lit(i - 1u) or v < lit(i + 1u))
                                    continue;
                                  float base{v};
                                  for(int k{-6}; k <= 6; ++k)
                                    base = std::min(base, lit(static_cast<std::size_t>(static_cast<std::ptrdiff_t>(i) + k)));
                                  if(v - base < 0.03f)
                                    continue;
                                  float const half{base + 0.5f * (v - base)};
                                  std::size_t l{i}, rr{i};
                                  while(l > i - 6u and lit(l - 1u) >= half)
                                    --l;
                                  while(rr < i + 6u and lit(rr + 1u) >= half)
                                    ++rr;
                                  if(l == i - 6u or rr == i + 6u)
                                    continue;
                                  double const left{static_cast<double>(l) - std::clamp((lit(l) - half) / std::max(lit(l) - lit(l - 1u), 1e-6f), 0.f, 1.f)};
                                  double const right{static_cast<double>(rr) + std::clamp((lit(rr) - half) / std::max(lit(rr) - lit(rr + 1u), 1e-6f), 0.f, 1.f)};
                                  widths += right - left;
                                  ++r.peaks;
                                  }
                              r.width = r.peaks ? widths / r.peaks : 0.;
                              std::vector<std::uint8_t> mark(std::size_t{big_w} * big_h, 0u);
                              double brighter{};
                              for(UINT y{}; y != big_h; ++y)
                                for(UINT x{4u}; x + 4u < big_w; ++x)
                                  {
                                  std::size_t const i{std::size_t{y} * big_w + x};
                                  if(lit(i) - 0.5f * (lit(i - 4u) + lit(i + 4u)) > 0.02f)
                                    {
                                    mark[i] = 1u;
                                    auto const add{[&](std::size_t j, std::size_t k) { return on[j * 4u + k] - off[j * 4u + k]; }};
                                    for(std::size_t k{}; k != 3u; ++k)
                                      r.added[k] += add(i, k) - 0.5f * (add(i - 4u, k) + add(i + 4u, k));
                                    brighter += 1.;
                                    }
                                  }
                              for(double & a: r.added)
                                a = brighter > 0. ? a / brighter : 0.;
                              // the streaks: union-find over the marked pixels, each joined to its marked neighbours above
                              std::vector<std::uint32_t> parent(mark.size());
                              auto const root{[&](std::uint32_t a) -> std::uint32_t
                                                {
                                                  while(parent[a] != a)
                                                    a = parent[a] = parent[parent[a]];
                                                  return a;
                                                }};
                              for(std::size_t i{}; i != mark.size(); ++i)
                                parent[i] = static_cast<std::uint32_t>(i);
                              for(UINT y{1u}; y != big_h; ++y)
                                for(UINT x{1u}; x + 1u < big_w; ++x)
                                  {
                                  std::size_t const i{std::size_t{y} * big_w + x};
                                  if(not mark[i])
                                    continue;
                                  for(std::size_t const j: {i - big_w - 1u, i - big_w, i - big_w + 1u, i - 1u})
                                    if(mark[j])
                                      parent[root(static_cast<std::uint32_t>(j))] = root(static_cast<std::uint32_t>(i));
                                  }
                              std::vector<std::uint32_t> top(mark.size(), UINT32_MAX), bottom(mark.size(), 0u), count(mark.size(), 0u);
                              for(std::size_t i{}; i != mark.size(); ++i)
                                if(mark[i])
                                  {
                                  std::uint32_t const c{root(static_cast<std::uint32_t>(i))};
                                  std::uint32_t const y{static_cast<std::uint32_t>(i / big_w)};
                                  top[c] = std::min(top[c], y);
                                  bottom[c] = std::max(bottom[c], y);
                                  ++count[c];
                                  }
                              double pixels{}, weighted{}, short_pixels{};
                              for(std::size_t c{}; c != mark.size(); ++c)
                                if(count[c])
                                  {
                                  double const high{static_cast<double>(bottom[c] - top[c] + 1u)};
                                  pixels += count[c];
                                  weighted += high * count[c];
                                  if(high < 3. * r.width)
                                    short_pixels += count[c];
                                  }
                              r.length = pixels > 0. ? weighted / pixels : 0.;
                              r.short_share = pixels > 0. ? short_pixels / pixels : 0.;
                              return r;
                            }};
  auto const thunder_scene{[&](std::string name, float height_m) -> scene_t
                             {
                               scene_t s{low_scene(std::move(name), atmosphere_kind_e::sulphur_dioxide, r_so2, height_m, 1.f)};
                               s.weather = 1.f;
                               s.snow = true;
                               s.precipitation = 3u;
                               return s;
                             }};
  double full_width[2]{}, half_width[2]{};
  for(float const height_m: {2.f, 1200.f})
    for(bool const half: {false, true})
      {
      std::string const where{height_m < 10.f ? "ground" : "air"};
      scene_t rain{thunder_scene("so2_thunder_rain_" + where + (half ? "_half" : ""), height_m)};
      scene_t dry{rain};
      dry.precipitation = 1u;
      ground_t const ground{make_ground(rain, big_w, big_h, height_m, 10000.f)};
      std::vector<float> const rain_p{draw_sized(g, rain, big_w, big_h, half, ground.depth)};
      std::vector<float> const dry_p{draw_sized(g, dry, big_w, big_h, half, ground.depth)};
      std::vector<float> const shown{over_ground(rain_p, ground, true)};
      big_picture(rain.name, shown, 1.f);
      shaft_count_t const seen{rain_seen(rain_p, dry_p, ground)};
      std::printf("      %s: %d pixels lit by the streaks, %d shaft(s) over the ground 2..40 km away\n", rain.name.c_str(), seen.streak_pixels,
                  seen.shafts);
      check(measure(rain_p).finite and seen.streak_pixels > 2000, (rain.name + ": the rain's streaks plainly seen (over 2000 pixels)").c_str());
      check(seen.shafts >= 1, (rain.name + ": at least one rain shaft seen").c_str());
      // W4 criterion 4: not fog: the ridge 10 km ahead keeps its squares' contrast through the rain, its haze and shafts
      double const kept{ground_contrast(shown, ground, 9000.f, 11000.f)
                        / ground_contrast(over_ground(std::vector<float>(rain_p.size(), 0.f), ground, true), ground, 9000.f, 11000.f)};
      std::printf("      %s: the ridge 10 km ahead keeps %.2f of its contrast\n", rain.name.c_str(), kept);
      check(kept > 0.3, (rain.name + ": in the rain (fog 0) the ground 10 km away keeps a third of its contrast and more").c_str());
      // W5 criterion 5: long and thin, grey-blue, the eye still (vertical streaks, no round specks)
      streak_shape_t const shape{streak_shape(rain_p, dry_p)};
      std::printf("      %s: streaks %.2f px wide (%d peaks), %.1f px long, %.1fx; %.3f of their pixels in runs under 3 widths; light added "
                  "r %.4f g %.4f b %.4f\n",
                  rain.name.c_str(), shape.width, shape.peaks, shape.length, shape.length / std::max(shape.width, 1e-6), shape.short_share,
                  shape.added[0], shape.added[1], shape.added[2]);
      (half ? half_width : full_width)[height_m < 10.f ? 0 : 1] = shape.width;
      if(not half)
        check(shape.length >= 12. * shape.width, (rain.name + ": still eye, streaks at least 12x as long as wide").c_str());
      check(shape.short_share < 0.25, (rain.name + ": still eye, under a quarter of the streak pixels in round specks").c_str());
      check(shape.added[2] >= shape.added[0], (rain.name + ": the rain's light grey-blue (blue at least red), not cream").c_str());
      if(height_m < 10.f and not half)
        {
        // (a) the rain's gate by the cover over the eye: the deck's; without it the haze of sulphur dioxide (cover 0.45 at
        // intensity 1, no weather) lets little fall
        scene_t bare{rain};
        bare.storm = 0.f;
        bare.intensity = 1.f;
        bare.weather = 0.f;  // no overcast region over the eye
        scene_t bare_dry{bare};
        bare_dry.precipitation = 1u;
        shaft_count_t const bare_seen{rain_seen(draw_sized(g, bare, big_w, big_h, false, ground.depth),
                                                draw_sized(g, bare_dry, big_w, big_h, false, ground.depth), ground)};
        std::printf("      without the storm deck (the kind's haze, intensity 1, no weather): %d pixels lit by the streaks\n", bare_seen.streak_pixels);
        check(seen.streak_pixels > 3 * bare_seen.streak_pixels, "so2: full rain under the storm deck, little under the kind's own haze");
        }
      }
  for(int k{}; k != 2; ++k)
    {
    std::printf("      rain %s: streak width %.2f px at full size, %.2f px at half size laid over the picture\n", k ? "air" : "ground", full_width[k],
                half_width[k]);
    check(half_width[k] > 0. and half_width[k] <= full_width[k] + 2.,
          (std::string{"so2 rain "} + (k ? "air" : "ground") + ": at half size the streaks no more than 2 px wider than at full size").c_str());
    }
  // W5 criterion 5: the eye flying forward at 200 m/s at 1.2 km under the deck: the streaks slant by the eye's way, at half
  // size as the game draws them
  {
    scene_t moving{thunder_scene("so2_thunder_rain_air_moving", 1200.f)};
    vec_t const up{normalized(moving.eye)};
    vec_t const east{normalized(cross(vec_t{0.f, 1.f, 0.f}, up))};
    vec_t const north{cross(up, east)};
    vec_t forward{moving.look - moving.eye};
    forward = normalized(forward - up * dot(forward, up));
    moving.eye_v = {200.f * dot(forward, east), 200.f * dot(forward, north), 0.f};
    scene_t dry{moving};
    dry.precipitation = 1u;
    ground_t const ground{make_ground(moving, big_w, big_h, 1200.f, 10000.f)};
    std::vector<float> const rain_p{draw_sized(g, moving, big_w, big_h, true, ground.depth)};
    std::vector<float> const dry_p{draw_sized(g, dry, big_w, big_h, true, ground.depth)};
    big_picture(moving.name, over_ground(rain_p, ground, true), 1.f);
    shaft_count_t const seen{rain_seen(rain_p, dry_p, ground)};
    streak_shape_t const shape{streak_shape(rain_p, dry_p)};
    std::printf("      %s (east %.1f north %.1f m/s): %d pixels lit by the streaks, streaks %.2f px wide, vertical runs %.1f px\n", moving.name.c_str(),
                static_cast<double>(moving.eye_v.x), static_cast<double>(moving.eye_v.y), seen.streak_pixels, shape.width, shape.length);
    check(measure(rain_p).finite and seen.streak_pixels > 2000, "so2 rain, the eye at 200 m/s: the streaks plainly seen (over 2000 pixels)");
  }
  // W4 criterion 3: lightning you can see by day, under the Thunderstorm preset's deck on sulphur dioxide (lightning 3, no
  // rain here, fog 0): from the ground and from the air under the deck (1.2 km), by day and at night, each at the first time
  // from 1000 s on that a flash about the eye 3..12 km ahead has its bolt (its first strike) at half its power or more
  {
    auto const lightning_values{[&](float seconds) -> std::array<float, clouds_value_count>
                                  {
                                    settings_t settings{};
                                    settings.lightning = 3u;
                                    settings.storm = 1.f;
                                    clouds_planet_t planet{};
                                    planet.kind = atmosphere_kind_e::sulphur_dioxide;
                                    planet.radius = r_so2;
                                    planet.kind_weight = 1.f;
                                    planet.day_s = 30.f * 3600.f;
                                    planet.day_fade = 1.f;
                                    planet.spin = -1.f;
                                    clouds_frame_t now{};
                                    now.seconds = seconds;
                                    now.flicker_s = seconds;
                                    std::array<float, clouds_value_count> v{};
                                    (void)clouds_values(settings, settings, planet, now, v);
                                    return v;
                                  }};
    float when{-1.f};
    for(int i{}; i != 60 * 900 and when < 0.f; ++i)
      {
      float const seconds{1000.f + static_cast<float>(i) / 60.f};
      std::array<float, clouds_value_count> const v{lightning_values(seconds)};
      for(std::size_t k{}; k != 4u; ++k)
        {
        vec_t const at{v[136u + k * 4u], v[137u + k * 4u], v[138u + k * 4u]};
        float const km{std::sqrt(dot(at, at)) * r_so2 / 1000.f};
        // ahead: west (east under 0) within 35 degrees of the way looked
        if(v[160u + k] > 0.5f and dot(at, at) < 0.25f and km > 3.f and km < 12.f and -at.x > 1.4f * std::fabs(at.y))
          when = seconds;
        }
      }
    check(when > 0.f, "lightning 3: a flash about the eye 3..12 km ahead with its bolt within 15 minutes of the schedule");
    // flashes seen in 5 s spans under the deck, at Frequent (any flash about the eye lifts the deck seen from under it)
    int spans{}, seen_spans{};
    for(int span{}; span != 60; ++span)
      {
      bool seen{};
      for(int i{}; i != 5 * 60 and not seen; ++i)
        {
        std::array<float, clouds_value_count> const v{lightning_values(2000.f + static_cast<float>(span * 5) + static_cast<float>(i) / 60.f)};
        for(std::size_t k{}; k != 4u; ++k)
          seen = seen or (v[152u + k] > 0.3f and v[136u + k * 4u] * v[136u + k * 4u] + v[137u + k * 4u] * v[137u + k * 4u] < 0.25f);
        }
      ++spans;
      seen_spans += seen ? 1 : 0;
      }
    std::printf("      lightning 3: a flash about the eye in %d of %d spans of 5 s\n", seen_spans, spans);
    check(seen_spans * 10 >= spans * 9, "lightning 3: under a storm deck a flash at least every 5 s (90% of 5 s spans and more)");
    for(bool const night: {false, true})
      for(float const height_m: {2.f, 1200.f})
        {
        if(when < 0.f)
          break;
        std::string const name{std::string{"so2_thunder_bolt_"} + (height_m < 10.f ? "ground" : "air") + (night ? "_night" : "_day")};
        scene_t lit{low_scene(name, atmosphere_kind_e::sulphur_dioxide, r_so2, height_m, 1.f)};
        lit.weather = 1.f;
        lit.lightning = 3u;
        lit.seconds = when;
        if(night)
          lit.sun = {-1.f, -0.25f, 0.6f};
        float const show{night ? 2.f : 1.f};
        scene_t flash_only{lit};
        flash_only.bolt = false;
        scene_t dark{lit};
        dark.lightning = 0u;
        ground_t const ground{make_ground(lit, big_w, big_h, height_m, 10000.f)};
        std::vector<float> const lit_p{draw_sized(g, lit, big_w, big_h, false, ground.depth)};
        std::vector<float> const flash_p{draw_sized(g, flash_only, big_w, big_h, false, ground.depth)};
        std::vector<float> const dark_p{draw_sized(g, dark, big_w, big_h, false, ground.depth)};
        std::vector<float> shown{over_ground(lit_p, ground, not night, night ? 0.02f : 1.f)};
        big_picture(name, shown, show);
        // the brightest lit cloud against the same cloud without the flash; the bolt's pixels; the sky's lift
        double ratio{}, bolt_pixels{};
        for(std::size_t i{}; i != lit_p.size() / 4u; ++i)
          {
          double const with{flash_p[i * 4u] + flash_p[i * 4u + 1u] + flash_p[i * 4u + 2u]};
          double const without{dark_p[i * 4u] + dark_p[i * 4u + 1u] + dark_p[i * 4u + 2u]};
          if(dark_p[i * 4u + 3u] > 0.5f and without > 1e-6)
            ratio = std::max(ratio, with / without);
          double const bolt{(lit_p[i * 4u] + lit_p[i * 4u + 1u] + lit_p[i * 4u + 2u]) - with};
          if(bolt > 0.3)
            bolt_pixels += 1.;
          }
        measure_t const sky_lit{measure_rows(flash_p, big_w, 0u, big_h / 3u)}, sky_dark{measure_rows(dark_p, big_w, 0u, big_h / 3u)};
        std::printf("      %s at %.3f s: the lit cloud %.1f times the cloud without the flash at its brightest; the sky %.5f against %.5f; "
                    "%.0f bolt pixels\n",
                    name.c_str(), static_cast<double>(when), ratio, sky_lit.light, sky_dark.light, bolt_pixels);
        // by day against the day-lit deck; at night the deck without it is black (nothing to compare with), it is lit
        if(night)
          check(measure(lit_p).finite and measure(flash_p).light > 0.01, (name + ": the flash lights the deck at night").c_str());
        else
          check(measure(lit_p).finite and ratio >= 3., (name + ": the flash lights the deck to 3 times its own light and more").c_str());
        check(sky_lit.light > 1.1 * sky_dark.light, (name + ": the deck lifted all over (the sky's third 10% lighter and more)").c_str());
        check(bolt_pixels >= 30., (name + ": a bolt drawn (30 pixels and more)").c_str());
        if(not night and height_m < 10.f)
          {
          // at half size too, as the game draws it
          scene_t half_lit{lit};
          half_lit.name = name + "_half";
          std::vector<float> const half_p{draw_sized(g, half_lit, big_w, big_h, true, ground.depth)};
          big_picture(half_lit.name, over_ground(half_p, ground, true), show);
          check(measure(half_p).finite, (half_lit.name + ": drawn at half size").c_str());
          }
        }
  }
  // the weather menu open over a picture (W1), drawn as build_info_after draws it; W3 (W2 finding 2): in a 480-row
  // picture its rows scroll (the line of snow selected, rows hidden above and below, the keys' help in view), in a
  // 1440-row one all of them show
  for(auto const [w, h, name]: {std::tuple{640u, 480u, "weather_menu_480"}, std::tuple{960u, 1440u, "weather_menu_1440"}})
    {
    std::size_t const selected{1u + static_cast<std::size_t>(weather_row_e::snow)};
    std::vector<std::uint8_t> const menu{draw_menu(g.device, g.ctx, w, h, selected)};
    check(menu.size() == std::size_t{w} * h * 3u, (std::string{"render: the weather menu drawn by Dear ImGui's backend, "} + name).c_str());
    if(not menu.empty())
      compare(name, menu, w, h);
    // W4 criterion 5: drawn twice in a frame the menu is as drawn once but for its text's soft edges (the box, its edge and
    // the selected line's bar opaque)
    std::vector<std::uint8_t> const twice{draw_menu(g.device, g.ctx, w, h, selected, 2)};
    std::size_t differ{};
    for(std::size_t i{}; i + 2u < std::min(menu.size(), twice.size()); i += 3u)
      if(menu[i] != twice[i] or menu[i + 1u] != twice[i + 1u] or menu[i + 2u] != twice[i + 2u])
        ++differ;
    std::printf("      %s drawn twice in a frame: %zu of %u pixels differ from once\n", name, differ, w * h);
    check(twice.size() == menu.size() and differ * 100u < std::size_t{w} * h,
          (std::string{"render: the weather menu drawn twice in a frame as once but for the text's edges (under 1% of pixels), "} + name).c_str());
    }
  std::printf("render: %d picture(s) in %s; %d compared with a reference, %d different%s\n", pictures, out_dir.c_str(), compared,
              differed, update ? " (references made again)" : "");
  std::printf(failures ? "FAILED (%d failure(s))\n" : "PASSED (%d failure(s))\n", failures);
  return failures ? 1 : 0;
  }
