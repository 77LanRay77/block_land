#include "render/ShaderSources.h"

// 相鄰的字串常值會自動接在一起，藉此共用程式片段
#define FY_COMMON R"glsl(
layout(std140) uniform Frame {
  mat4 uVP, uIVP, uSVP;
  vec4 uCam;    // xyz 相機位置（xz 取 1024 餘數） w 時間
  vec4 uSun;    // 主光源方向，w = 陰影開關
  vec4 uSunC;   // 主光源顏色，w = 夜晚程度
  vec4 uAmbS;   // 天空環境光，w = 最低亮度
  vec4 uAmbG;   // 地面反光，w = 火光閃爍
  vec4 uZen;    // 天頂色，w = 星光
  vec4 uHor;    // 地平線色，w = 雲量門檻
  vec4 uGlow;   // 太陽暈，w = 強度
  vec4 uFog;    // x 霧終點 y 霧海濃度 z 霧海高度 w 薄霧
  vec4 uEnv;    // x 眼睛所在流體 y 陰影半徑 z 曝光 w 風
  vec4 uSunD;   // 真正的太陽方向，w = 眼睛所在天光
  vec4 uWatC;   // 水中霧色，w = 濃度
  vec4 uDyn[4]; // 動態光源（相對相機位置，w = 半徑）
};
uniform sampler2D uNoise;

// 世界座標每 1024 格重複一次，雜訊取樣才不會有接縫
#define W(p, k) ((p) * (float(k) / 1024.))

float hash12(vec2 p) {
  vec3 q = fract(vec3(p.xyx) * .1031);
  q += dot(q, q.yzx + 33.33);
  return fract((q.x + q.y) * q.z);
}

vec3 skyBase(vec3 d) {
  float h = clamp(d.y, 0., 1.), t = pow(h, .52);
  vec3 c = mix(uHor.rgb, uZen.rgb, t);
  float s = max(dot(d, uSunD.xyz), 0.);
  return c + uGlow.rgb * uGlow.w * (pow(s, 4.) * .34 * (1. - t * .75) + pow(s, 36.) * .5);
}

// 遠景霧、低處霧海與水中能見度
vec3 fogged(vec3 c, vec3 p) {
  float d = length(p);
  vec3 dir = p / max(d, 1e-4);
  if (uEnv.x > .5) return mix(c, uWatC.rgb, 1. - exp(-d * uWatC.w));
  float open = uSunD.w, far = 1. - exp(-pow(d / uFog.x * 1.34, 6.)), haze = (1. - exp(-d * uFog.w)) * open;
  float k = .075, a = uFog.y * exp(-clamp(uCam.y - uFog.z, -30., 200.) * k), q = p.y * k;
  float m = a * d * (abs(q) < .002 ? 1. : (1. - exp(-q)) / q);
  m = (1. - exp(-min(m, 20.))) * open;
  vec3 farColor = skyBase(normalize(vec3(dir.x, max(dir.y, .015), dir.z)));
  vec3 mistColor = mix(farColor, uAmbS.rgb * 1.15 + uSunC.rgb * .2, .55);
  c = mix(c, mistColor, m * .88);
  return mix(c, farColor, max(far, haze * .62));
}

#ifdef LDR
vec3 tone(vec3 x) {
  x *= uEnv.z;
  x = (x * (2.51 * x + .03)) / (x * (2.43 * x + .59) + .14);
  return pow(clamp(x, 0., 1.), vec3(1. / 2.2));
}
#define FINAL(c) tone(c)
#else
#define FINAL(c) min(c, vec3(60.))
#endif
)glsl"

#define FY_LIGHTING R"glsl(
uniform sampler2DShadow uShadow;

float shadowAt(vec3 p, vec3 n) {
  if (uSun.w < .5) return 1.;
  vec4 s = uSVP * vec4(p + n * .07, 1.);
  vec3 c = s.xyz * .5 + .5;
  vec2 e = abs(s.xy);
  float edge = max(e.x, e.y);
  if (edge > .99 || c.z > 1.) return 1.;
  float t = 1. / float(textureSize(uShadow, 0).x);
  c.z -= .0006;
  float r = texture(uShadow, c) * 2.;
  r += texture(uShadow, vec3(c.xy + vec2(-1.1, -.6) * t, c.z));
  r += texture(uShadow, vec3(c.xy + vec2(.6, -1.1) * t, c.z));
  r += texture(uShadow, vec3(c.xy + vec2(1.1, .6) * t, c.z));
  r += texture(uShadow, vec3(c.xy + vec2(-.6, 1.1) * t, c.z));
  return mix(r / 6., 1., smoothstep(.82, .98, edge));
}

vec3 blockLight(float b) {
  return mix(vec3(1., .36, .10), vec3(1., .74, .42), b) * b * b * 1.75 * uAmbG.w;
}

// 天光、方塊光、環境遮蔽與陽光；leaf 為葉片的透光程度
vec3 lit(vec3 albedo, vec3 N, vec3 p, float sky, float blk, float ao, float leaf, float cloud) {
  for (int i = 0; i < 4; i++)
    if (uDyn[i].w > 0.) blk = max(blk, clamp(1. - length(p - uDyn[i].xyz) / uDyn[i].w, 0., 1.) * .92);
  float sb = pow(sky, 2.1), nl = dot(N, uSun.xyz), diffuse = mix(max(nl, 0.), clamp(nl * .35 + .52, 0., 1.), leaf);
  float open = smoothstep(.5, .92, sky), shade = diffuse * open > .001 ? shadowAt(p, N) : 0.;
  vec3 ambient = mix(uAmbG.rgb, uAmbS.rgb, N.y * .5 + .5) * sb + vec3(.55, .68, 1.) * uAmbS.w * (.35 + .65 * ao);
  ambient *= .92 + .08 * abs(N.x);
  return albedo * (ambient * ao + uSunC.rgb * (diffuse * shade * open * mix(1., ao, .35) * cloud) + blockLight(blk) * mix(1., ao, .6));
}
)glsl"

// 解開網格產生器打包的頂點，格式見 ChunkMesher.h
#define FY_DECODE R"glsl(
layout(location = 0) in uvec3 aD;
const float AO[4] = float[4](.42, .62, .82, 1.);
const vec3 NRM[8] = vec3[8](vec3(1, 0, 0), vec3(-1, 0, 0), vec3(0, 1, 0), vec3(0, -1, 0), vec3(0, 0, 1), vec3(0, 0, -1), vec3(0, 1, 0), vec3(0, 1, 0));
#define POSITION vec3(float(aD.x & 1023u) / 32. - 2., float(aD.x >> 20) / 16. - 2., float((aD.x >> 10) & 1023u) / 32. - 2.)
#define TEXCOORD vec2(float(aD.y & 31u), float((aD.y >> 5) & 31u)) / 16.
#define LAYER int((aD.y >> 10) & 511u)
#define NORMAL ((aD.y >> 19) & 7u)
#define SWAY ((aD.y >> 24) & 3u)

vec3 wind(vec3 p, vec3 w, uint sway) {
  float t = uCam.w, k = 6.2831853 / 1024.;
  if (sway == 1u) {  // 花草：只有上半部擺動
    float g = sin(t * 1.3 + w.x * k * 88. + w.z * k * 41.) * .6 + sin(t * 2.7 + w.x * k * 210. - w.z * k * 170.) * .4;
    p.x += g * .085 * uEnv.w;
    p.z += sin(t * 1.7 + w.z * k * 120.) * .055 * uEnv.w;
  } else if (sway == 2u) {  // 樹葉：整體輕微晃動
    p += vec3(sin(t * 1.1 + w.x * k * 190. + w.y * .9), sin(t * 1.5 + w.z * k * 230.) * .6, cos(t * 1.2 + w.z * k * 170. + w.y * .7)) * .032 * uEnv.w;
  }
  return p;
}
)glsl"

namespace fy::shader {

// ───────────────────────── 地形 ─────────────────────────

const Source chunk = {FY_COMMON FY_DECODE R"glsl(
#ifdef ITEM
uniform mat4 uModel;
uniform vec2 uL;
uniform vec4 uCell;  // 屬於世界裡的哪一格；w 為 0 代表不屬於任何地方（拿在手上、掉在地上）
#else
uniform vec3 uOff;
uniform vec2 uWOff;
#endif
out vec3 vP;       // 相對相機的位置
out vec3 vW;       // 世界座標
out vec2 vUV;
out vec3 vL;       // 天光、方塊光、環境遮蔽
out vec3 vT;       // 染色
flat out int vLay;
flat out vec3 vN;
flat out ivec3 vF; // 自發光等級、旗標、透光程度（百分比）

void main() {
  vec3 p = POSITION;
  uint n = NORMAL, sway = SWAY, tint = aD.z >> 16;
  vUV = TEXCOORD;
  vLay = LAYER;
  vF = ivec3(int((aD.y >> 26) & 3u), int(aD.y >> 28), n == 6u ? (sway == 2u ? 70 : 100) : sway == 2u ? 38 : 0);
  vT = vec3(float(tint & 31u) / 31., float((tint >> 5) & 63u) / 63., float((tint >> 11) & 31u) / 31.);
  float ao = AO[(aD.y >> 22) & 3u];
#ifdef ITEM
  vN = normalize(mat3(uModel) * NRM[n]);
  vP = (uModel * vec4(p - .5, 1.)).xyz;
  vW = p + uCell.xyz;
  vL = vec3(uL, ao);
#else
  vN = NRM[n];
  vec3 w = p + vec3(uWOff.x, 0., uWOff.y);
  vW = w;
  vP = wind(p, w, sway) + uOff;
  vL = vec3(float(aD.z & 255u) / 255., float((aD.z >> 8) & 255u) / 255., ao);
#endif
  gl_Position = uVP * vec4(vP, 1.);
}
)glsl",
                      FY_COMMON FY_LIGHTING R"glsl(
uniform sampler2DArray uTex;
in vec3 vP;
in vec3 vW;
in vec2 vUV;
in vec3 vL;
in vec3 vT;
flat in int vLay;
flat in vec3 vN;
flat in ivec3 vF;
#ifdef CRACK
uniform float uCrack;
#endif
#ifdef ITEM
uniform vec4 uCell;
#endif
out vec4 o;

void main() {
#ifdef CRACK
  vec4 k = texture(uTex, vec3(vUV, uCrack));
  if (k.a < .04) discard;
  o = vec4(FINAL(k.rgb * k.rgb * (.25 + .75 * max(vL.x, vL.y))), k.a * .92);
#else
  vec4 t = texture(uTex, vec3(vUV, float(vLay)));
  vec3 albedo;
  float emission = 0., coverage = 1.;
#ifdef CUT
  // 遠處的縮圖會讓葉子變稀疏，依縮圖層級補回一些不透明度
  vec2 dx = dFdx(vUV * 128.), dy = dFdy(vUV * 128.);
  float lod = max(0., .5 * log2(max(dot(dx, dx), dot(dy, dy)))), a = t.a * (1. + lod * .28);
#ifdef A2C
  coverage = clamp((a - .45) / max(fwidth(a), .0002) + .5, 0., 1.);
  if (coverage < .03) discard;
#else
  if (a < .5) discard;
#endif
  albedo = t.rgb * vT;
#else
  // 不透明貼圖的 alpha 另有用途：1→0.5 為染色權重，0.5→0 為自發光
  float weight = clamp((1. - t.a) * 2., 0., 1.);
  emission = clamp((.5 - t.a) * 2., 0., 1.);
  albedo = t.rgb * mix(vec3(1.), vT, weight);
#endif
  float cloud = 1.;
#ifdef ITEM
  if (uCell.w > .5) {
#else
  {
#endif
  // 每格深淺略有不同，大範圍再加上斑駁變化，減少重複感
  vec3 cell = floor(vW - vN * .02);
  albedo *= .94 + .12 * hash12(cell.xz + cell.y * 7.31);
  albedo *= .80 + .40 * (texture(uNoise, W(vW.xz, 9)).r * .6 + texture(uNoise, W(vW.xz, 31)).g * .4);
  // 雲影
  cloud = 1. - .55 * smoothstep(uHor.w, uHor.w + .2, texture(uNoise, W(vW.xz, 2) + uCam.w * .0022).r * .62 + texture(uNoise, W(vW.xz, 5) + uCam.w * .004).g * .38);
  }
  if ((vF.y & 1) == 1) {  // 泡在水裡：加上水底的焦散光紋
    float n = texture(uNoise, W(vW.xz, 96) + uCam.w * .018).r, m = texture(uNoise, W(vW.xz, 117) - uCam.w * .021).g;
    cloud *= .55 + 2.6 * pow(max(0., 1. - abs(n - m) * 2.4), 9.);
    albedo *= vec3(.62, .86, .9);
  }
  float glow = float(vF.x);
  vec3 c = lit(albedo, vN, vP, vL.x, vL.y, vL.z, float(vF.z) * .01, cloud);
  c += albedo * (emission * 3.2 + (glow > 2.5 ? 3.4 : glow > 1.5 ? 1.5 : glow > .5 ? .6 : 0.));
  o = vec4(FINAL(fogged(c, vP)), coverage);
#endif
}
)glsl"};

const Source shadow = {FY_COMMON FY_DECODE R"glsl(
uniform vec3 uOff;
uniform vec2 uWOff;
out vec2 vUV;
flat out int vLay;
void main() {
  vec3 p = POSITION;
  vUV = TEXCOORD;
  vLay = LAYER;
  gl_Position = uSVP * vec4(wind(p, p + vec3(uWOff.x, 0., uWOff.y), SWAY) + uOff, 1.);
}
)glsl",
                       R"glsl(
uniform sampler2DArray uTex;
in vec2 vUV;
flat in int vLay;
void main() {
#ifdef CUT
  if (texture(uTex, vec3(vUV, float(vLay))).a < .5) discard;
#endif
}
)glsl"};

// ───────────────────────── 水 ─────────────────────────

const Source water = {FY_COMMON FY_DECODE R"glsl(
uniform vec3 uOff;
uniform vec2 uWOff;
out vec3 vP;
out vec3 vW;
out vec3 vL;         // 天光、方塊光、水深
out float vFoam;
flat out vec3 vN;
flat out int vKind;  // 1 = 溫泉
flat out int vSide;

void main() {
  vec3 p = POSITION;
  uint n = NORMAL, extra = aD.z >> 16;
  vec3 w = p + vec3(uWOff.x, 0., uWOff.y);
  if (SWAY == 3u) {
    float k = 6.2831853 / 1024.;
    p.y += (sin(uCam.w * 1.1 + w.x * k * 110. + w.z * k * 60.) + sin(uCam.w * 1.7 - w.z * k * 140. + w.x * k * 30.)) * .022;
  }
  vN = NRM[n];
  vW = w;
  vP = p + uOff;
  vL = vec3(float(aD.z & 255u) / 255., float((aD.z >> 8) & 255u) / 255., float(extra & 31u) / 31.);
  vFoam = float((extra >> 5) & 31u) / 31.;
  vKind = int((extra >> 10) & 3u);
  vSide = n == 2u ? 0 : 1;
  gl_Position = uVP * vec4(vP, 1.);
}
)glsl",
                      FY_COMMON FY_LIGHTING R"glsl(
in vec3 vP;
in vec3 vW;
in vec3 vL;
in float vFoam;
flat in vec3 vN;
flat in int vKind;
flat in int vSide;
out vec4 o;

void main() {
  float t = uCam.w, d = length(vP);
  vec3 V = -vP / d;
  vec2 q = vW.xz;
  bool side = vSide == 1, spring = vKind == 1;
  // 側面是往下流的瀑布，水面則由三層雜訊疊成波紋
  vec2 flow = side ? vec2(q.x + q.y, vW.y + t * 2.2) : q;
  vec2 n1 = texture(uNoise, W(flow, 44) + t * vec2(.010, .007)).rg - .5;
  vec2 n2 = texture(uNoise, W(flow, 118) + t * vec2(-.016, .013)).rg - .5;
  vec2 n3 = texture(uNoise, W(flow, 330) + t * vec2(.03, -.024)).rg - .5;
  vec2 ripple = (n1 * .9 + n2 * .7 + n3 * .45) * mix(.34, .12, clamp(d / 140., 0., 1.));
  vec3 N = side ? normalize(vN + vec3(ripple.x, 0., ripple.y) * .6) : normalize(vec3(ripple.x, 1., ripple.y));
  float sky = vL.x, sb = pow(sky, 2.1), depth = vL.z, night = uSunC.w;
  float shade = shadowAt(vP, vec3(0, 1, 0)) * smoothstep(.5, .92, sky);

  if (!gl_FrontFacing && !side) {  // 從水裡往上看
    vec3 c = mix(uHor.rgb, uZen.rgb, .4) * sb * (.8 + n2.x * 1.6) + uSunC.rgb * pow(max(dot(-V, uSun.xyz), 0.), 24.) * shade;
    o = vec4(FINAL(fogged(c, vP)), .62);
    return;
  }

  float fresnel = .025 + .975 * pow(1. - max(dot(N, V), 0.), 5.);
  vec3 R = reflect(-V, N);
  R.y = abs(R.y) + .01;
  R = normalize(R);
  float sunward = max(dot(R, uSun.xyz), 0.);
  vec3 reflection = skyBase(R) * sb;
  float sparkle = pow(sunward, 420.) * 7. + pow(sunward, 60.) * .25;
  vec3 ambient = uAmbS.rgb * sb + vec3(.5, .65, 1.) * uAmbS.w, direct = uSunC.rgb * max(uSun.y, 0.) * shade;

  vec3 shallow = spring ? vec3(.38, .72, .62) : vec3(.10, .50, .46), deep = spring ? vec3(.22, .55, .50) : vec3(.010, .090, .17);
  vec3 body = mix(shallow, deep, smoothstep(0., .85, depth)) * (ambient * .95 + direct * .42 + blockLight(vL.y) * .6);
  vec3 c = body * (1. - fresnel) + reflection * fresnel + uSunC.rgb * sparkle * shade;
  float a = mix(mix(spring ? .72 : .36, .95, smoothstep(0., .5, depth)), 1., fresnel);

  // 岸邊碎浪
  float fn = texture(uNoise, W(q, 150) + t * .02).r * .6 + texture(uNoise, W(q, 370) - t * .03).g * .4;
  float band = sin(vFoam * 7. - t * 1.25 + fn * 5.) * .5 + .5;
  float foam = side ? smoothstep(.52, .72, texture(uNoise, W(flow, 260)).r) * .6 : smoothstep(.50, .72, vFoam * .62 + (fn - .5) * .9 + band * .16) * step(.02, vFoam);
  c = mix(c, (ambient * .95 + direct * .6) * vec3(.95, .99, 1.), foam * .72);
  a = max(a, foam * .8);

  // 夜光藻：夜晚的淺灘會泛起藍光
  if (!spring && night > .05 && sky > .6) {
    float speck = pow(texture(uNoise, W(q, 410) + t * .012).b, 3.) * 3.2;
    float wave = pow(max(0., sin(depth * 26. - t * 1.1 + n1.x * 7.)), 3.);
    float strength = (1. - smoothstep(.02, .30, depth)) * night;
    c += vec3(.03, .40, 1.) * strength * (speck * .55 + wave * .34 + foam * 1.25) * .62;
  }
  if (spring) c += vec3(.05, .10, .08) * n2.x;
  o = vec4(FINAL(fogged(c, vP)), a);
}
)glsl"};

// ───────────────────────── 天空 ─────────────────────────

const Source sky = {R"glsl(
out vec2 vN;
void main() {
  vN = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2)) * 2. - 1.;
  gl_Position = vec4(vN, 1., 1.);
}
)glsl",
                    FY_COMMON R"glsl(
in vec2 vN;
out vec4 o;

float cloudNoise(vec2 p) {
  float t = uCam.w * .0032;
  return texture(uNoise, p * .055 + t).r * .55 + texture(uNoise, p * .15 + t * 1.6).g * .27 + texture(uNoise, p * .42 - t * 1.2).r * .12 + texture(uNoise, p * 1.1 + t).g * .06;
}

void main() {
  vec4 h = uIVP * vec4(vN, 1., 1.);
  vec3 d = normalize(h.xyz / h.w);
  if (uEnv.x > .5) {
    o = vec4(FINAL(uWatC.rgb * (1. + max(d.y, 0.) * .8)), 1.);
    return;
  }
  vec3 c = skyBase(d), S = uSunD.xyz, M = -S;
  float s = dot(d, S), m = dot(d, M), visible = smoothstep(-.06, .03, d.y);
  c += (vec3(1., .86, .6) * smoothstep(.99935, .99972, s) * 26. + uGlow.rgb * pow(max(s, 0.), 900.) * 3.) * visible;

  if (uZen.w > .01) {
    // 星空隨月亮緩緩轉動：把方向投影到立方體的六個面再撒星
    vec3 a = normalize(cross(M, vec3(0, .4, .9))), b = cross(a, M), q = vec3(dot(d, a), dot(d, b), m), aq = abs(q);
    vec2 uv = aq.z > max(aq.x, aq.y) ? q.xy / aq.z + 7. : aq.x > aq.y ? q.yz / aq.x + 19. : q.xz / aq.y + 31.;
    vec2 g = uv * 58., id = floor(g), f = fract(g) - .5;
    float r = hash12(id);
    vec2 off = vec2(hash12(id + 3.1), hash12(id + 7.7)) - .5;
    float star = r > .72 ? smoothstep(.16 * (r - .5), 0., length(f - off * .7)) : 0., twinkle = .65 + .35 * sin(uCam.w * (1. + r * 3.) + r * 40.);
    c += mix(vec3(.7, .82, 1.), vec3(1., .86, .68), hash12(id + 1.7)) * star * twinkle * uZen.w * (.4 + 9. * (r - .72)) * visible;
    // 銀河
    float milky = exp(-pow(q.y * 2.6 + (texture(uNoise, q.xz * .4).r - .5) * 1.1, 2.)) * texture(uNoise, q.xz * .9 + .3).g;
    c += vec3(.16, .20, .36) * milky * uZen.w * .22 * visible;
    // 月亮
    vec2 mp = q.xy / .038;
    float ml = length(mp);
    if (m > 0. && ml < 1.35) {
      float disc = smoothstep(1., .93, ml), crater = texture(uNoise, mp * .13 + .2).r;
      vec3 moon = vec3(.95, .96, .9) * (.72 + .5 * crater) * (.75 + .25 * smoothstep(1.4, -.6, mp.x * .7 + mp.y * .3));
      c = mix(c, moon * 1.7, disc * visible * min(1., uZen.w * 1.5));
    }
    c += vec3(.30, .40, .62) * pow(max(m, 0.), 180.) * .35 * uZen.w * visible;
  }

  if (d.y > .01) {  // 雲
    vec2 p = d.xz / (d.y + .10) * 1.15;
    float n = cloudNoise(p), a = smoothstep(uHor.w, uHor.w + .17, n) * smoothstep(.01, .16, d.y);
    if (a > .003) {
      float toward = cloudNoise(p + normalize(S.xz + 1e-4) * .16 * (S.y > -.05 ? 1. : -1.)), bright = clamp(.52 + (n - toward) * 5., 0., 1.);
      vec3 shaded = mix(uHor.rgb, uZen.rgb, .35) * .72 + uAmbS.rgb * .24;
      vec3 sunlit = uAmbS.rgb * 1.05 + uSunC.rgb * .46 + uGlow.rgb * uGlow.w * (.12 + .5 * pow(max(s, 0.), 6.));
      c = mix(c, mix(shaded, sunlit, bright * (1. - a * .25) + .1), a * .9);
    }
  }
  o = vec4(FINAL(c), 1.);
}
)glsl"};

// ───────────────────────── 生物與道具：以著色方塊組成 ─────────────────────────

const Source box = {FY_COMMON R"glsl(
layout(location = 0) in vec3 aP;
layout(location = 1) in vec3 aN;
layout(location = 2) in vec4 iX;  // 3×4 變換矩陣的三列
layout(location = 3) in vec4 iY;
layout(location = 4) in vec4 iZ;
layout(location = 5) in vec4 iColor;
layout(location = 6) in vec4 iLight;
out vec3 vP;
out vec3 vN;
out vec4 vC;
out vec4 vL;
out float vH;
void main() {
  vec4 p = vec4(aP, 1.);
  vP = vec3(dot(iX, p), dot(iY, p), dot(iZ, p));
  vN = vec3(dot(iX.xyz, aN), dot(iY.xyz, aN), dot(iZ.xyz, aN));
  vC = iColor;
  vL = iLight;
  vH = aP.y;
#ifdef SHADOW
  gl_Position = uSVP * vec4(vP, 1.);
#else
  gl_Position = uVP * vec4(vP, 1.);
#endif
}
)glsl",
                    FY_COMMON FY_LIGHTING R"glsl(
in vec3 vP;
in vec3 vN;
in vec4 vC;
in vec4 vL;
in float vH;
out vec4 o;
void main() {
#ifndef SHADOW
  vec3 albedo = vC.rgb * vC.rgb * (.90 + .16 * vH);
  albedo = mix(albedo, vec3(.9, .12, .08), vL.z * .6);  // 受傷時泛紅
  vec3 c = lit(albedo, normalize(vN), vP, vL.x, vL.y, 1., 0., 1.) + albedo * vC.a * 3.4;
  o = vec4(FINAL(fogged(c, vP)), 1.);
#endif
}
)glsl"};

// ───────────────────────── 粒子 ─────────────────────────

const Source particle = {FY_COMMON R"glsl(
layout(location = 0) in vec2 aQ;
layout(location = 1) in vec4 iP;  // 位置、大小
layout(location = 2) in vec4 iC;  // 顏色
layout(location = 3) in vec4 iT;  // 貼圖層（負值為純色）、uv 起點、uv 大小
layout(location = 4) in vec4 iL;  // 天光、方塊光、自發光、旋轉
uniform vec3 uR;
uniform vec3 uU;
out vec2 vQ;
out vec4 vC;
out vec4 vL;
out vec3 vP;
out vec3 vT;
void main() {
  float s = sin(iL.w), c = cos(iL.w);
  vec2 q = mat2(c, s, -s, c) * aQ;
  vP = iP.xyz + (uR * q.x + uU * q.y) * iP.w;
  if (iT.x < -2.5) {  // 雨絲：沿著落下方向拉長
    vec3 axis = normalize(vec3(iT.y, 1., iT.z));
    vP = iP.xyz + normalize(cross(axis, normalize(iP.xyz) + vec3(.001, 0., .002))) * aQ.x * .011 + axis * aQ.y * iP.w;
  }
  vQ = aQ;
  vC = iC;
  vL = iL;
  vT = vec3(iT.yz + (aQ * .5 + .5) * iT.w, iT.x);
  gl_Position = uVP * vec4(vP, 1.);
}
)glsl",
                         FY_COMMON FY_LIGHTING R"glsl(
uniform sampler2DArray uTex;
in vec2 vQ;
in vec4 vC;
in vec4 vL;
in vec3 vP;
in vec3 vT;
out vec4 o;
void main() {
  vec3 albedo = vC.rgb;
  float a = vC.a;
  if (vT.z >= 0.) {
    vec4 t = texture(uTex, vT);
    if (t.a < .02) discard;
    albedo *= t.rgb;
  } else if (vT.z >= -1.5) {
    a *= smoothstep(1., .55, length(vQ));  // 圓形柔邊
  }
  if (a < .01) discard;
  vec3 c = albedo * (uAmbS.rgb * pow(vL.x, 2.1) + uSunC.rgb * .45 * smoothstep(.5, .92, vL.x) + blockLight(vL.y) + vec3(.55, .68, 1.) * uAmbS.w) + albedo * vL.z;
  o = vec4(FINAL(fogged(c, vP)), a);
}
)glsl"};

// ───────────────────────── 選取框與光束 ─────────────────────────

const Source line = {FY_COMMON R"glsl(
layout(location = 0) in vec3 aP;
void main() {
  vec4 p = uVP * vec4(aP, 1.);
  p.z -= .0006 * p.w;
  gl_Position = p;
}
)glsl",
                     FY_COMMON R"glsl(
uniform vec4 uC;
out vec4 o;
void main() { o = vec4(FINAL(uC.rgb), uC.a); }
)glsl"};

const Source beam = {FY_COMMON R"glsl(
layout(location = 0) in vec3 aP;
uniform vec3 uO;  // 起點
uniform vec3 uD;  // 方向
uniform vec3 uS;  // 起始寬、結束寬、長度
out vec3 vP;
out vec2 vB;
void main() {
  vec3 r = normalize(cross(uD, vec3(0, 1, 0))), u = cross(r, uD);
  float w = mix(uS.x, uS.y, aP.x);
  vP = uO + uD * aP.x * uS.z + r * aP.y * w + u * aP.z * w;
  vB = vec2(aP.x, abs(aP.y) + abs(aP.z));
  gl_Position = uVP * vec4(vP, 1.);
}
)glsl",
                     FY_COMMON R"glsl(
uniform vec4 uC;
in vec3 vP;
in vec2 vB;
out vec4 o;
void main() {
  float d = length(vP);
  float f = pow(1. - vB.x, 1.6) * smoothstep(0., .02, vB.x) * (1. - exp(-pow(d * .03, 2.))) * exp(-pow(d / uFog.x * 1.1, 4.));
  o = vec4(FINAL(uC.rgb * f * uC.a), f);
}
)glsl"};

// ───────────────────────── 後製：光暈與最終合成 ─────────────────────────

#define FY_FULLSCREEN R"glsl(
out vec2 v;
void main() {
  v = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
  gl_Position = vec4(v * 2. - 1., 0., 1.);
}
)glsl"

const Source bloomDown = {FY_FULLSCREEN, R"glsl(
in vec2 v;
out vec4 o;
uniform sampler2D uA;
uniform vec2 uT;
uniform float uThreshold;
void main() {
  vec3 c = texture(uA, v).rgb * 4.;
  c += texture(uA, v + uT * vec2(-1, -1)).rgb + texture(uA, v + uT * vec2(1, -1)).rgb;
  c += texture(uA, v + uT * vec2(-1, 1)).rgb + texture(uA, v + uT * vec2(1, 1)).rgb;
  c /= 8.;
  if (uThreshold > 0.) {
    c = min(c, vec3(24.));
    c *= smoothstep(uThreshold, uThreshold * 2.6, max(c.r, max(c.g, c.b)));
  }
  o = vec4(c, 1.);
}
)glsl"};

const Source bloomUp = {FY_FULLSCREEN, R"glsl(
in vec2 v;
out vec4 o;
uniform sampler2D uA;
uniform vec2 uT;
uniform float uStrength;
void main() {
  vec3 c = texture(uA, v + uT * vec2(-2, 0)).rgb + texture(uA, v + uT * vec2(2, 0)).rgb;
  c += texture(uA, v + uT * vec2(0, -2)).rgb + texture(uA, v + uT * vec2(0, 2)).rgb;
  c += 2. * (texture(uA, v + uT * vec2(-1, -1)).rgb + texture(uA, v + uT * vec2(1, -1)).rgb);
  c += 2. * (texture(uA, v + uT * vec2(-1, 1)).rgb + texture(uA, v + uT * vec2(1, 1)).rgb);
  o = vec4(c / 12. * uStrength, 1.);
}
)glsl"};

const Source compose = {FY_FULLSCREEN, R"glsl(
in vec2 v;
out vec4 o;
uniform sampler2D uA;  // 場景
uniform sampler2D uB;  // 光暈
uniform vec4 uP;       // 曝光、光暈強度、時間、是否在流體中
uniform vec3 uQ;       // 受傷、變暗、模糊
uniform vec2 uT;

vec3 aces(vec3 x) { return clamp((x * (2.51 * x + .03)) / (x * (2.43 * x + .59) + .14), 0., 1.); }
float hash(vec2 p) {
  vec3 q = fract(vec3(p.xyx) * .1031);
  q += dot(q, q.yzx + 33.33);
  return fract((q.x + q.y) * q.z);
}

void main() {
  vec2 u = v;
  if (uP.w > .5) u += vec2(sin(v.y * 22. + uP.z * 1.7), cos(v.x * 19. + uP.z * 1.4)) * .0022;
  vec3 c = texture(uA, u).rgb;
  if (uQ.z > 0.) {  // 選單開啟時的背景模糊
    for (int i = 0; i < 24; i++) {
      float a = float(i) * 2.39996, r = sqrt(float(i) + .5) * 2.4 * uQ.z;
      c += texture(uA, u + vec2(cos(a), sin(a)) * r * uT).rgb;
    }
    c /= 25.;
  }
  c += texture(uB, u).rgb * uP.y;
  c *= uP.x;
  c = max(mix(vec3(dot(c, vec3(.2126, .7152, .0722))), c, 1.10), 0.);
  c = pow(aces(c), vec3(1. / 2.2));
  c = mix(c, c * c * (3. - 2. * c), .22);
  c += vec3(-.006, .002, .010) * (1. - c) + vec3(.010, .004, -.010) * c;
  vec2 q = v - .5;
  float edge = dot(q, q);
  c *= 1. - edge * .42;
  c = mix(c, vec3(.55, .05, .04), uQ.x * smoothstep(.08, .55, edge));
  c *= 1. - uQ.y;
  c += (hash(gl_FragCoord.xy + fract(uP.z) * 61.) - .5) / 255.;  // 去除色帶
  o = vec4(c, 1.);
}
)glsl"};

}  // namespace fy::shader
