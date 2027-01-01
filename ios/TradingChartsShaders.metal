#include <metal_stdlib>
using namespace metal;

struct VertexOut {
  float4 position [[position]];
  float4 color;
};

struct Uniforms {
  float2 viewportSize;
};

vertex VertexOut trading_charts_vertex(uint vertexId [[vertex_id]],
                                       const device float *vertices [[buffer(0)]],
                                       constant Uniforms &uniforms [[buffer(1)]]) {
  uint offset = vertexId * 6;
  float2 point = float2(vertices[offset], vertices[offset + 1]);
  float2 safeSize = max(uniforms.viewportSize, float2(1.0));
  float2 normalized = point / safeSize;
  VertexOut out;
  out.position = float4(normalized.x * 2.0 - 1.0,
                        1.0 - normalized.y * 2.0,
                        0.0,
                        1.0);
  out.color = float4(vertices[offset + 2], vertices[offset + 3],
                     vertices[offset + 4], vertices[offset + 5]);
  return out;
}

fragment float4 trading_charts_fragment(VertexOut in [[stage_in]]) {
  return in.color;
}

vertex VertexOut trading_charts_crosshair_vertex(
    uint vertexId [[vertex_id]], uint instanceId [[instance_id]],
    constant Uniforms &uniforms [[buffer(1)]],
    constant float4 *lines [[buffer(2)]]) {
  float4 pattern = lines[2];
  bool vertical = instanceId < uint(pattern.x);
  float4 axis = lines[vertical ? 0 : 1];
  uint segment = vertical ? instanceId : instanceId - uint(pattern.x);
  float start = axis.z + float(segment) * pattern.w;
  float end = pattern.w == 0.0 ? axis.w : min(start + pattern.z, axis.w);
  float4 bounds = vertical ? float4(axis.x, start, axis.y, end)
                           : float4(start, axis.x, end, axis.y);
  float2 point(vertexId < 2 ? bounds.z : bounds.x, (vertexId & 1) ? bounds.w : bounds.y);
  float2 uv = point / max(uniforms.viewportSize, float2(1.0));
  VertexOut out;
  out.position = float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
  out.color = lines[3];
  return out;
}

fragment float4 trading_charts_crosshair_fragment(VertexOut in [[stage_in]]) {
  return in.color;
}

struct TextInstance {
  float4 rect;
  float4 color;
  float4 border;
  float4 params;
};

struct TextVertex {
  float4 position [[position]];
  float2 local;
  float2 size [[flat]];
  float4 color [[flat]];
  float4 border [[flat]];
  float4 params [[flat]];
};

vertex TextVertex trading_charts_text_vertex(
    uint vertexId [[vertex_id]], uint instanceId [[instance_id]],
    const device TextInstance *instances [[buffer(0)]],
    constant float2 &viewport [[buffer(1)]]) {
  constexpr float2 corners[] = {{0, 0}, {1, 0}, {0, 1}, {0, 1}, {1, 0}, {1, 1}};
  TextInstance item = instances[instanceId];
  float pad = item.params.x < 0 ? 1.0 : 0.0;
  float2 offset = corners[vertexId] * (item.rect.zw + 2.0 * pad) - pad;
  float2 point = (item.rect.xy + offset) / viewport;
  TextVertex out;
  out.position = float4(point.x * 2.0 - 1.0, 1.0 - point.y * 2.0, 0.0, 1.0);
  out.local = offset;
  out.size = item.rect.zw;
  out.color = item.color;
  out.border = item.border;
  out.params = item.params;
  return out;
}

fragment float4 trading_charts_text_fragment(
    TextVertex in [[stage_in]], texture2d<float, access::read> atlas [[texture(0)]]) {
  if (in.params.x >= 0.0) {
    float4 texel = atlas.read(uint2(in.params.xy + in.local));
    if (in.params.z > 0.0) {
      return float4(texel.rgb / max(texel.a, 1e-6), texel.a * in.color.a);
    }
    return float4(in.color.rgb, in.color.a * texel.r);
  }
  float2 halfSize = in.size * 0.5;
  float radius = clamp(in.params.z, 0.0, min(halfSize.x, halfSize.y));
  float2 d = abs(in.local - halfSize) - halfSize + radius;
  float dist = length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - radius;
  float coverage = saturate(0.5 - dist);
  float stroke = in.border.a * (coverage - saturate(0.5 - dist - in.params.w));
  float fill = in.color.a * (coverage - stroke);
  float alpha = stroke + fill;
  return float4((in.border.rgb * stroke + in.color.rgb * fill) / max(alpha, 1e-6), alpha);
}
