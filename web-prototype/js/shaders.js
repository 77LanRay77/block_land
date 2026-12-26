/* 方嶼 — GLSL 著色器 */
const Shaders = (() => {
  const HEAD = `#version 300 es
precision highp float; precision highp int; precision highp sampler2DArray; precision highp sampler2DShadow; precision highp sampler2D;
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
  vec4 uEnv;    // x 所在流體 y 陰影半徑 z 曝光 w 風
  vec4 uSunD;   // 真正的太陽方向，w = 眼睛所在天光
  vec4 uWatC;   // 水中霧色，w = 濃度
  vec4 uDyn[4]; // 動態光源（相對相機位置，w = 半徑）
};
uniform sampler2D uNoise;
#define W(p,k) ((p)*(float(k)/1024.))
float hash12(vec2 p){ vec3 q=fract(vec3(p.xyx)*.1031); q+=dot(q,q.yzx+33.33); return fract((q.x+q.y)*q.z); }
vec3 skyBase(vec3 d){
  float h=clamp(d.y,0.,1.), t=pow(h,.52);
  vec3 c=mix(uHor.rgb,uZen.rgb,t);
  float s=max(dot(d,uSunD.xyz),0.);
  c+=uGlow.rgb*uGlow.w*(pow(s,4.)*.34*(1.-t*.75)+pow(s,36.)*.5);
  return c;
}
vec3 fogged(vec3 c, vec3 p){
  float d=length(p); vec3 dir=p/max(d,1e-4);
  if(uEnv.x>.5) return mix(c,uWatC.rgb,1.-exp(-d*uWatC.w));
  float open=uSunD.w, f=1.-exp(-pow(d/uFog.x*1.34,6.)), hz=(1.-exp(-d*uFog.w))*open;
  float k=.075, a=uFog.y*exp(-clamp(uCam.y-uFog.z,-30.,200.)*k), q=p.y*k, m=a*d*(abs(q)<.002?1.:(1.-exp(-q))/q);
  m=(1.-exp(-min(m,20.)))*open;
  vec3 fc=skyBase(normalize(vec3(dir.x,max(dir.y,.015),dir.z)));
  vec3 mc=mix(fc,uAmbS.rgb*1.15+uSunC.rgb*.2,.55);
  c=mix(c,mc,m*.88); return mix(c,fc,max(f,hz*.62));
}
`;
  const LIGHT = `
uniform sampler2DShadow uShadow;
float shadowAt(vec3 p, vec3 n){
  if(uSun.w<.5) return 1.;
  vec4 s=uSVP*vec4(p+n*.07,1.); vec3 c=s.xyz*.5+.5; vec2 e=abs(s.xy); float edge=max(e.x,e.y);
  if(edge>.99||c.z>1.) return 1.;
  float r=0., t=1./float(textureSize(uShadow,0).x); c.z-=.0006;
  r+=texture(uShadow,c)*2.;
  r+=texture(uShadow,vec3(c.xy+vec2(-1.1,-.6)*t,c.z)); r+=texture(uShadow,vec3(c.xy+vec2(.6,-1.1)*t,c.z));
  r+=texture(uShadow,vec3(c.xy+vec2(1.1,.6)*t,c.z)); r+=texture(uShadow,vec3(c.xy+vec2(-.6,1.1)*t,c.z));
  return mix(r/6.,1.,smoothstep(.82,.98,edge));
}
vec3 blockLight(float b){ float k=b*b; return mix(vec3(1.,.36,.10),vec3(1.,.74,.42),b)*k*1.75*uAmbG.w; }
/* fol：葉片的透光程度 */
vec3 lit(vec3 alb, vec3 N, vec3 p, float sky, float blk, float ao, float fol, float cloud){
  for(int i=0;i<4;i++) if(uDyn[i].w>0.) blk=max(blk,clamp(1.-length(p-uDyn[i].xyz)/uDyn[i].w,0.,1.)*.92);
  float sb=pow(sky,2.1), nl=dot(N,uSun.xyz), dif=mix(max(nl,0.),clamp(nl*.35+.52,0.,1.),fol);
  float open=smoothstep(.5,.92,sky), sh=dif*open>.001?shadowAt(p,N):0.;
  vec3 amb=mix(uAmbG.rgb,uAmbS.rgb,N.y*.5+.5)*sb+vec3(.55,.68,1.)*uAmbS.w*(.35+.65*ao);
  amb*=.92+.08*abs(N.x);
  return alb*(amb*ao+uSunC.rgb*(dif*sh*open*mix(1.,ao,.35)*cloud)+blockLight(blk)*mix(1.,ao,.6));
}
`;
  const OUT = `
#ifdef LDR
vec3 tone(vec3 x){ x*=uEnv.z; x=(x*(2.51*x+.03))/(x*(2.43*x+.59)+.14); return pow(clamp(x,0.,1.),vec3(1./2.2)); }
#define FINAL(c) tone(c)
#else
#define FINAL(c) min(c,vec3(60.))
#endif
`;
  const DECODE = `
layout(location=0) in uvec3 aD;
const float AO[4]=float[4](.42,.62,.82,1.);
const vec3 NRM[8]=vec3[8](vec3(1,0,0),vec3(-1,0,0),vec3(0,1,0),vec3(0,-1,0),vec3(0,0,1),vec3(0,0,-1),vec3(0,1,0),vec3(0,1,0));
#define POS vec3(float(aD.x&1023u)/32.-2.,float(aD.x>>20)/16.-2.,float((aD.x>>10)&1023u)/32.-2.)
#define UVC vec2(float(aD.y&31u),float((aD.y>>5)&31u))/16.
vec3 wind(vec3 p, vec3 w, uint sway){
  float t=uCam.w, k=6.2831853/1024.;
  if(sway==1u){ float g=sin(t*1.3+w.x*k*88.+w.z*k*41.)*.6+sin(t*2.7+w.x*k*210.-w.z*k*170.)*.4; p.x+=g*.085*uEnv.w; p.z+=(sin(t*1.7+w.z*k*120.)*.055)*uEnv.w; }
  else if(sway==2u){ p+=vec3(sin(t*1.1+w.x*k*190.+w.y*.9),sin(t*1.5+w.z*k*230.)*.6,cos(t*1.2+w.z*k*170.+w.y*.7))*.032*uEnv.w; }
  return p;
}
`;

  const S = {};
  S.chunk = {
    v: HEAD + DECODE + `
#ifdef ITEM
uniform mat4 uModel; uniform vec2 uL;
#else
uniform vec3 uOff; uniform vec2 uWOff;
#endif
out vec3 vP; out vec3 vW; out vec2 vUV; out vec3 vL; out vec3 vT; flat out int vLay; flat out vec3 vN; flat out ivec3 vF;
void main(){
  vec3 p=POS; uint n=(aD.y>>19)&7u, sway=(aD.y>>24)&3u;
  vUV=UVC; vLay=int((aD.y>>10)&511u); vF=ivec3(int((aD.y>>26)&3u),int(aD.y>>28),n==6u?(sway==2u?70:100):sway==2u?38:0);
  uint tn=aD.z>>16; vT=vec3(float(tn&31u)/31.,float((tn>>5)&63u)/63.,float((tn>>11)&31u)/31.);
#ifdef ITEM
  vN=normalize(mat3(uModel)*NRM[n]); vec4 q=uModel*vec4(p-.5,1.); vP=q.xyz; vW=p; vL=vec3(uL,AO[(aD.y>>22)&3u]);
#else
  vN=NRM[n]; vec3 w=p+vec3(uWOff.x,0.,uWOff.y); p=wind(p,w,sway); vW=w; vP=p+uOff;
  vL=vec3(float(aD.z&255u)/255.,float((aD.z>>8)&255u)/255.,AO[(aD.y>>22)&3u]);
#endif
  gl_Position=uVP*vec4(vP,1.);
}`,
    f: HEAD + LIGHT + OUT + `
uniform sampler2DArray uTex;
in vec3 vP; in vec3 vW; in vec2 vUV; in vec3 vL; in vec3 vT; flat in int vLay; flat in vec3 vN; flat in ivec3 vF;
#ifdef CRACK
uniform float uCrack;
#endif
out vec4 o;
void main(){
#ifdef CRACK
  vec4 k=texture(uTex,vec3(vUV,uCrack)); if(k.a<.04) discard; o=vec4(FINAL(k.rgb*k.rgb*(.25+.75*max(vL.x,vL.y))),k.a*.92); return;
#endif
  vec4 t=texture(uTex,vec3(vUV,float(vLay)));
  vec3 alb; float em=0., cov=1.;
#ifdef CUT
  vec2 dx=dFdx(vUV*128.), dy=dFdy(vUV*128.); float lod=max(0.,.5*log2(max(dot(dx,dx),dot(dy,dy))));
  float a=t.a*(1.+lod*.28);
#ifdef A2C
  cov=clamp((a-.45)/max(fwidth(a),.0002)+.5,0.,1.); if(cov<.03) discard;
#else
  if(a<.5) discard;
#endif
  alb=t.rgb*vT;
#else
  float tw=clamp((1.-t.a)*2.,0.,1.); em=clamp((.5-t.a)*2.,0.,1.); alb=t.rgb*mix(vec3(1.),vT,tw);
#endif
  float cloud=1., ao=vL.z;
#ifndef ITEM
  vec3 c=floor(vW-vN*.02); alb*=.94+.12*hash12(c.xz+c.y*7.31);
  float mac=texture(uNoise,W(vW.xz,9)).r*.6+texture(uNoise,W(vW.xz,31)).g*.4; alb*=.80+.40*mac;
  cloud=1.-.55*smoothstep(uHor.w,uHor.w+.2,texture(uNoise,W(vW.xz,2)+uCam.w*.0022).r*.62+texture(uNoise,W(vW.xz,5)+uCam.w*.004).g*.38);
#endif
  float g=float(vF.x); vec3 L;
  if((vF.y&1)==1){
    float n=texture(uNoise,W(vW.xz,96)+uCam.w*.018).r, m=texture(uNoise,W(vW.xz,117)-uCam.w*.021).g;
    cloud*=.55+2.6*pow(max(0.,1.-abs(n-m)*2.4),9.); alb*=vec3(.62,.86,.9);
  }
  L=lit(alb,vN,vP,vL.x,vL.y,ao,float(vF.z)*.01,cloud);
  L+=alb*(em*3.2+(g>2.5?3.4:g>1.5?1.5:g>.5?.6:0.))*(vF.y<8?1.:1.);
  o=vec4(FINAL(fogged(L,vP)),cov);
}`
  };
  S.shadow = {
    v: HEAD + DECODE + `
uniform vec3 uOff; uniform vec2 uWOff; out vec2 vUV; flat out int vLay;
void main(){ vec3 p=POS; vUV=UVC; vLay=int((aD.y>>10)&511u); p=wind(p,p+vec3(uWOff.x,0.,uWOff.y),(aD.y>>24)&3u); gl_Position=uSVP*vec4(p+uOff,1.); }`,
    f: HEAD + `uniform sampler2DArray uTex; in vec2 vUV; flat in int vLay;
void main(){
#ifdef CUT
  if(texture(uTex,vec3(vUV,float(vLay))).a<.5) discard;
#endif
}`
  };
  S.water = {
    v: HEAD + DECODE + `
uniform vec3 uOff; uniform vec2 uWOff;
out vec3 vP; out vec3 vW; out vec4 vL; out float vFoam; flat out vec3 vN; flat out int vK; flat out int vSide;
void main(){
  vec3 p=POS; uint n=(aD.y>>19)&7u, tn=aD.z>>16; vec3 w=p+vec3(uWOff.x,0.,uWOff.y);
  if(((aD.y>>24)&3u)==3u){ float k=6.2831853/1024.; p.y+=(sin(uCam.w*1.1+w.x*k*110.+w.z*k*60.)+sin(uCam.w*1.7-w.z*k*140.+w.x*k*30.))*.022; }
  vN=NRM[n]; vW=w; vP=p+uOff; vL=vec4(float(aD.z&255u)/255.,float((aD.z>>8)&255u)/255.,float(tn&31u)/31.,0.); vFoam=float((tn>>5)&31u)/31.; vK=int((tn>>10)&3u); vSide=n==2u?0:1;
  gl_Position=uVP*vec4(vP,1.);
}`,
    f: HEAD + LIGHT + OUT + `
in vec3 vP; in vec3 vW; in vec4 vL; in float vFoam; flat in vec3 vN; flat in int vK; flat in int vSide; out vec4 o;
void main(){
  float t=uCam.w, d=length(vP); vec3 V=-vP/d; vec2 q=vW.xz;
  vec2 fl=vSide==1?vec2(q.x+q.y,vW.y*1.0+t*2.2):q;
  vec2 n1=texture(uNoise,W(fl,44)+t*vec2(.010,.007)).rg-.5, n2=texture(uNoise,W(fl,118)+t*vec2(-.016,.013)).rg-.5, n3=texture(uNoise,W(fl,330)+t*vec2(.03,-.024)).rg-.5;
  vec2 nn=(n1*.9+n2*.7+n3*.45)*mix(.34,.12,clamp(d/140.,0.,1.));
  vec3 N=vSide==1?normalize(vN+vec3(nn.x,0.,nn.y)*.6):normalize(vec3(nn.x,1.,nn.y));
  float sky=vL.x, sb=pow(sky,2.1), dep=vL.z, night=uSunC.w;
  bool under=!gl_FrontFacing&&vSide==0;
  float sh=shadowAt(vP,vec3(0,1,0))*smoothstep(.5,.92,sky);
  if(under){ vec3 c=mix(uHor.rgb,uZen.rgb,.4)*sb*(.8+n2.x*1.6)+uSunC.rgb*pow(max(dot(-V,uSun.xyz),0.),24.)*sh; o=vec4(FINAL(fogged(c,vP)),.62); return; }
  float fr=.025+.975*pow(1.-max(dot(N,V),0.),5.); vec3 R=reflect(-V,N); R.y=abs(R.y)+.01;
  vec3 rf=skyBase(normalize(R))*sb;
  float sp=pow(max(dot(normalize(R),uSun.xyz),0.),420.)*7.+pow(max(dot(normalize(R),uSun.xyz),0.),60.)*.25;
  vec3 amb=uAmbS.rgb*sb+vec3(.5,.65,1.)*uAmbS.w, dl=uSunC.rgb*max(uSun.y,0.)*sh;
  vec3 shal=vec3(.10,.50,.46), deep=vec3(.010,.090,.17);
  if(vK==1){ shal=vec3(.38,.72,.62); deep=vec3(.22,.55,.50); }
  float dd=smoothstep(0.,.85,dep); vec3 body=mix(shal,deep,dd)*(amb*.95+dl*.42+blockLight(vL.y)*.6);
  float a=mix(vK==1?.72:.36,.95,smoothstep(0.,.5,dep));
  vec3 c=body*(1.-fr)+rf*fr+uSunC.rgb*sp*sh;
  a=mix(a,1.,fr);
  // 岸邊碎浪
  float fn=texture(uNoise,W(q,150)+t*.02).r*.6+texture(uNoise,W(q,370)-t*.03).g*.4;
  float band=sin(vFoam*7.-t*1.25+fn*5.)*.5+.5;
  float foam=vSide==1?smoothstep(.52,.72,texture(uNoise,W(fl,260)).r)*.6:smoothstep(.50,.72,vFoam*.62+(fn-.5)*.9+band*.16)*step(.02,vFoam);
  c=mix(c,(amb*.95+dl*.6)*vec3(.95,.99,1.),foam*.72); a=max(a,foam*.8);
  // 夜光藻：夜晚的淺灘會泛起藍光
  if(vK==0&&night>.05&&sky>.6){ float sk=pow(texture(uNoise,W(q,410)+t*.012).b,3.)*3.2, wv=pow(max(0.,sin(dep*26.-t*1.1+n1.x*7.)),3.); float sg=(1.-smoothstep(.02,.30,dep))*night; c+=vec3(.03,.40,1.)*sg*(sk*.55+wv*.34+foam*1.25)*.62; }
  if(vK==1) c+=vec3(.05,.10,.08)*n2.x;
  o=vec4(FINAL(fogged(c,vP)),a);
}`
  };
  S.sky = {
    v: HEAD + `out vec2 vN; void main(){ vec2 p=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2))*2.-1.; vN=p; gl_Position=vec4(p,1.,1.); }`,
    f: HEAD + OUT + `
in vec2 vN; out vec4 o;
float cloudN(vec2 p){ float t=uCam.w*.0032; return texture(uNoise,p*.055+t).r*.55+texture(uNoise,p*.15+t*1.6).g*.27+texture(uNoise,p*.42-t*1.2).r*.12+texture(uNoise,p*1.1+t).g*.06; }
void main(){
  vec4 h=uIVP*vec4(vN,1.,1.); vec3 d=normalize(h.xyz/h.w); 
  if(uEnv.x>.5){ o=vec4(FINAL(uWatC.rgb*(1.+max(d.y,0.)*.8)),1.); return; }
  vec3 c=skyBase(d); vec3 S=uSunD.xyz; float s=dot(d,S);
  float vis=smoothstep(-.06,.03,d.y);
  c+=(vec3(1.,.86,.6)*smoothstep(.99935,.99972,s)*26.+uGlow.rgb*pow(max(s,0.),900.)*3.)*vis;
  vec3 M=-S; float m=dot(d,M);
  if(uZen.w>.01){
    // 星空隨月亮緩緩轉動
    vec3 a=normalize(cross(M,vec3(0,.4,.9))), b=cross(a,M); vec3 q=vec3(dot(d,a),dot(d,b),m);
    vec3 aq=abs(q); vec2 uv=aq.z>max(aq.x,aq.y)?q.xy/aq.z+7.:aq.x>aq.y?q.yz/aq.x+19.:q.xz/aq.y+31.;
    vec2 g=uv*58., id=floor(g), f=fract(g)-.5; float r=hash12(id); vec2 off=vec2(hash12(id+3.1),hash12(id+7.7))-.5;
    float st=r>.72?smoothstep(.16*(r-.5),0.,length(f-off*.7)):0.; float tw=.65+.35*sin(uCam.w*(1.+r*3.)+r*40.);
    c+=mix(vec3(.7,.82,1.),vec3(1.,.86,.68),hash12(id+1.7))*st*tw*uZen.w*(.4+3.*pow(r-.72,1.)*3.)*vis;
    float mw=exp(-pow(q.y*2.6+(texture(uNoise,q.xz*.4).r-.5)*1.1,2.))*texture(uNoise,q.xz*.9+.3).g; c+=vec3(.16,.20,.36)*mw*uZen.w*.22*vis;
    vec2 mp=vec2(dot(d,a),dot(d,b))/.038; float ml=length(mp);
    if(m>0.&&ml<1.35){ float disc=smoothstep(1.,.93,ml), cr=texture(uNoise,mp*.13+.2).r; vec3 mc=vec3(.95,.96,.9)*(.72+.5*cr)*(.75+.25*smoothstep(1.4,-.6,mp.x*.7+mp.y*.3)); c=mix(c,mc*1.7,disc*vis*min(1.,uZen.w*1.5)); }
    c+=vec3(.30,.40,.62)*pow(max(m,0.),180.)*.35*uZen.w*vis;
  }
  if(d.y>.01){
    vec2 p=d.xz/(d.y+.10)*1.15+uCam.xz*0.; float cov=uHor.w, n=cloudN(p), a=smoothstep(cov,cov+.17,n)*smoothstep(.01,.16,d.y);
    if(a>.003){
      float n2=cloudN(p+normalize(S.xz+1e-4)*.16*(S.y>-.05?1.:-1.)), lt=clamp(.52+(n-n2)*5.,0.,1.);
      vec3 sc=mix(uHor.rgb,uZen.rgb,.35)*.72+uAmbS.rgb*.24, lc=uAmbS.rgb*1.05+uSunC.rgb*.46+uGlow.rgb*uGlow.w*(.12+.5*pow(max(s,0.),6.));
      c=mix(c,mix(sc,lc,lt*(1.-a*.25)+.1),a*.9);
    }
  }
  o=vec4(FINAL(c),1.);
}`
  };
  /* 生物、道具：以著色方塊組成 */
  S.box = {
    v: HEAD + `
layout(location=0) in vec3 aP; layout(location=1) in vec3 aN;
layout(location=2) in vec4 iA; layout(location=3) in vec4 iB; layout(location=4) in vec4 iC; layout(location=5) in vec4 iCol; layout(location=6) in vec4 iL;
out vec3 vP; out vec3 vN; out vec4 vC; out vec4 vL; out vec3 vO;
void main(){ vec4 p=vec4(aP,1.); vP=vec3(dot(iA,p),dot(iB,p),dot(iC,p)); vN=vec3(dot(iA.xyz,aN),dot(iB.xyz,aN),dot(iC.xyz,aN)); vC=iCol; vL=iL; vO=aP;
#ifdef SHADOW
  gl_Position=uSVP*vec4(vP,1.);
#else
  gl_Position=uVP*vec4(vP,1.);
#endif
}`,
    f: HEAD + LIGHT + OUT + `
in vec3 vP; in vec3 vN; in vec4 vC; in vec4 vL; in vec3 vO; out vec4 o;
void main(){
#ifndef SHADOW
  vec3 N=normalize(vN), alb=vC.rgb*vC.rgb; alb*=.90+.16*vO.y; alb=mix(alb,vec3(.9,.12,.08),vL.z*.6);
  vec3 c=lit(alb,N,vP,vL.x,vL.y,1.,0.,1.)+alb*vC.a*3.4; o=vec4(FINAL(fogged(c,vP)),1.);
#endif
}`
  };
  S.part = {
    v: HEAD + `
layout(location=0) in vec2 aQ; layout(location=1) in vec4 iP; layout(location=2) in vec4 iC; layout(location=3) in vec4 iT; layout(location=4) in vec4 iL;
uniform vec3 uR; uniform vec3 uU; out vec2 vQ; out vec4 vC; out vec4 vL; out vec3 vP; out vec3 vT;
void main(){ float s=sin(iL.w), c=cos(iL.w); vec2 q=mat2(c,s,-s,c)*aQ; vP=iP.xyz+(uR*q.x+uU*q.y)*iP.w; if(iT.x<-2.5){ vec3 ax=normalize(vec3(iT.y,1.,iT.z)); vP=iP.xyz+normalize(cross(ax,normalize(iP.xyz)+vec3(.001,0.,.002)))*aQ.x*.011+ax*aQ.y*iP.w; } vQ=aQ; vC=iC; vL=iL; vT=vec3(iT.yz+(aQ*.5+.5)*iT.w,iT.x); gl_Position=uVP*vec4(vP,1.); }`,
    f: HEAD + LIGHT + OUT + `
uniform sampler2DArray uTex; in vec2 vQ; in vec4 vC; in vec4 vL; in vec3 vP; in vec3 vT; out vec4 o;
void main(){
  vec3 alb; float a=vC.a;
  if(vT.z>=0.){ vec4 t=texture(uTex,vT); if(t.a<.02) discard; alb=t.rgb*vC.rgb; } else { alb=vC.rgb; a*=vT.z<-1.5?1.:smoothstep(1.,.55,length(vQ)); }
  if(a<.01) discard;
  vec3 c=alb*(uAmbS.rgb*pow(vL.x,2.1)+uSunC.rgb*.45*smoothstep(.5,.92,vL.x)+blockLight(vL.y)+vec3(.55,.68,1.)*uAmbS.w)+alb*vL.z; o=vec4(FINAL(fogged(c,vP)),a);
}`
  };
  S.line = {
    v: HEAD + `layout(location=0) in vec3 aP; void main(){ vec4 p=uVP*vec4(aP,1.); p.z-=.0006*p.w; gl_Position=p; }`,
    f: HEAD + OUT + `uniform vec4 uC; out vec4 o; void main(){ o=vec4(FINAL(uC.rgb),uC.a); }`
  };
  S.beam = {
    v: HEAD + `layout(location=0) in vec3 aP; uniform vec3 uO; uniform vec3 uD; uniform vec3 uS; out vec3 vP; out vec2 vB;
void main(){ vec3 r=normalize(cross(uD,vec3(0,1,0))), u=cross(r,uD); float w=mix(uS.x,uS.y,aP.x); vP=uO+uD*aP.x*uS.z+r*aP.y*w+u*aP.z*w; vB=vec2(aP.x,abs(aP.y)+abs(aP.z)); gl_Position=uVP*vec4(vP,1.); }`,
    f: HEAD + OUT + `uniform vec4 uC; in vec3 vP; in vec2 vB; out vec4 o; void main(){ float f=pow(1.-vB.x,1.6)*smoothstep(0.,.02,vB.x)*(1.-exp(-pow(length(vP)*.03,2.)))*exp(-pow(length(vP)/uFog.x*1.1,4.)); o=vec4(FINAL(uC.rgb*f*uC.a),f); }`
  };
  const QUAD = `#version 300 es
precision highp float; out vec2 v; void main(){ vec2 p=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2)); v=p; gl_Position=vec4(p*2.-1.,0.,1.); }`;
  const PH = `#version 300 es
precision highp float; in vec2 v; out vec4 o; uniform sampler2D uA; uniform sampler2D uB; uniform vec2 uT; uniform vec4 uP; uniform vec4 uQ; uniform vec4 uK;
`;
  S.down = { v: QUAD, f: PH + `
void main(){ vec3 c=texture(uA,v).rgb*4.; c+=texture(uA,v+uT*vec2(-1,-1)).rgb; c+=texture(uA,v+uT*vec2(1,-1)).rgb; c+=texture(uA,v+uT*vec2(-1,1)).rgb; c+=texture(uA,v+uT*vec2(1,1)).rgb; c/=8.;
  if(uP.x>0.){ c=min(c,vec3(24.)); float l=max(c.r,max(c.g,c.b)); c*=smoothstep(uP.x,uP.x*2.6,l); } o=vec4(c,1.); }` };
  S.up = { v: QUAD, f: PH + `
void main(){ vec3 c=vec3(0); c+=texture(uA,v+uT*vec2(-2,0)).rgb; c+=texture(uA,v+uT*vec2(2,0)).rgb; c+=texture(uA,v+uT*vec2(0,-2)).rgb; c+=texture(uA,v+uT*vec2(0,2)).rgb;
  c+=2.*texture(uA,v+uT*vec2(-1,-1)).rgb; c+=2.*texture(uA,v+uT*vec2(1,-1)).rgb; c+=2.*texture(uA,v+uT*vec2(-1,1)).rgb; c+=2.*texture(uA,v+uT*vec2(1,1)).rgb; o=vec4(c/12.*uP.x,1.); }` };
  S.final = { v: QUAD, f: PH + `
/* uP: x 曝光 y 光暈 z 時間 w 流體   uQ: x 受傷 y 睡眠 z 解析度x w 解析度y   uK: x LDR y 飢餓暗角 */
vec3 aces(vec3 x){ return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.); }
float h(vec2 p){ vec3 q=fract(vec3(p.xyx)*.1031); q+=dot(q,q.yzx+33.33); return fract((q.x+q.y)*q.z); }
void main(){
  vec2 u=v; if(uP.w>.5) u+=vec2(sin(v.y*22.+uP.z*1.7),cos(v.x*19.+uP.z*1.4))*.0022;
  vec3 c=texture(uA,u).rgb;
  if(uK.x<.5){
    c+=texture(uB,u).rgb*uP.y; c*=uP.x; float l=dot(c,vec3(.2126,.7152,.0722)); c=max(mix(vec3(l),c,1.10),0.);
    c=aces(c); c=pow(c,vec3(1./2.2)); c=mix(c,c*c*(3.-2.*c),.22); c+=vec3(-.006,.002,.010)*(1.-c)+vec3(.010,.004,-.010)*c;
  }
  vec2 q=v-.5; float vg=dot(q,q); c*=1.-vg*.42;
  c=mix(c,vec3(.55,.05,.04),uQ.x*smoothstep(.08,.55,vg)); c*=1.-uQ.y;
  c+=(h(gl_FragCoord.xy+fract(uP.z)*61.)-.5)/255.;
  o=vec4(c,1.);
}` };
  return S;
})();
