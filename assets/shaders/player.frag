#version 310 es
// SPDX-License-Identifier: AGPL-3.0-only
precision lowp float;
precision lowp int;

layout(location = COLOR0) in vec4 v_color;
layout(location = TEXCOORD0) in vec2 v_texCoord;
layout(binding = 0) uniform sampler2D u_tex0;
layout(std140, binding = 0) uniform fs_ub
{
  vec2 blue_cyan_rotation;
};

layout(location = SV_Target0) out vec4 FragColor;

vec3 hue_to_rgb(float hue, float chroma, float x)
{
  if ((0.0 <= hue) && (hue < 60.0))
    return vec3(chroma, x, 0.0);

  if ((60.0 <= hue) && (hue < 120.0))
    return vec3(x, chroma, 0.0);

  if ((120.0 <= hue) && (hue < 180.0))
    return vec3(0.0, chroma, x);

  if ((180.0 <= hue) && (hue < 240.0))
    return vec3(0.0, x, chroma);

  if ((240.0 <= hue) && (hue < 300.0))
    return vec3(x, 0.0, chroma);

  return vec3(chroma, 0.0, x);
}

vec3 body_color(vec3 fragment_color)
{
  float c_min = min(fragment_color.r, min(fragment_color.g, fragment_color.b));
  float c_max = max(fragment_color.r, max(fragment_color.g, fragment_color.b));
  float chroma = c_max - c_min;
  float hue = 0.0;

  if (chroma == 0.0)
    hue = 0.0;
  else if (c_max == fragment_color.r)
    hue = 60.0 * mod((fragment_color.g - fragment_color.b) / chroma, 6.0);
  else if (c_max == fragment_color.g)
    hue = 60.0 * ((fragment_color.b - fragment_color.r) / chroma + 2.0);
  else
    hue = 60.0 * ((fragment_color.r - fragment_color.g) / chroma + 4.0);

  if (hue < 0.0)
    hue += 360.0;

  const float r_div_2 = 360.0 / 6.0 / 2.0;
  const float blue_min = 240.0 - r_div_2;
  const float blue_max = 240.0 + r_div_2;
  const float cyan_min = 180.0 - r_div_2;
  const float cyan_max = 180.0 + r_div_2;

  float blue_offset = blue_cyan_rotation.x;
  float cyan_offset = blue_cyan_rotation.y;

  float ref_hue = hue;

  if ((blue_min <= hue) && (hue <= blue_max))
    hue += blue_offset;
  else if ((cyan_min <= hue) && (hue <= cyan_max))
    hue += cyan_offset;

  if (hue != ref_hue)
    {
      if (hue >= 360.0)
        hue -= 360.0;
      else if (hue < 0.0)
        hue += 360.0;

      float value = c_max;
      float saturation = (value == 0.0) ? 0.0 : (chroma / value);

      float x = chroma * (1.0 - abs(mod(hue / 60.0, 2.0) - 1.0));
      float m = value - chroma;

      fragment_color.rgb = hue_to_rgb(hue, chroma, x) + vec3(m, m, m);
    }

  return fragment_color;
}

vec3 eye_color(float k)
{
  float r =
    (k <= 0.471)
    ? (k / 3.4)
    : (k < 0.574)
    ? (k / 2.0 - 0.097)
    : (8.0 * k - 4.4);
  float g = (k <= 0.37903)
    ? 0.77 * k + 0.036
    : 3.4816 * k * k * k - 0.78336 * k * k + 0.0587752 * k + 0.2285312;
  float b = 1.9 * k / (1.0 + 0.2 * k) - 0.025;
  return vec3(r, g, b);
}

void main()
{
  vec4 fragment_color = texture(u_tex0, v_texCoord);

  if ((fragment_color.r == fragment_color.g)
      && (fragment_color.r == fragment_color.b)
      && (0.157 < fragment_color.r)
      && (fragment_color.r < 0.6))
    fragment_color.rgb = eye_color(fragment_color.r);
  else
    fragment_color.rgb = body_color(fragment_color.rgb);

  FragColor = fragment_color * v_color;
}
