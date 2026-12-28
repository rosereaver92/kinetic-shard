// The native scene supplies world-space geometry, joint matrices and effects.
const pre = `#version 300 es
precision highp float;
precision highp int;
`;
const project = `
uniform vec3 eye, rightV, upV, lookV;
uniform vec2 scale;
uniform bool mirror;
vec4 project(vec3 p){
    if(mirror) p.y=-p.y;
    vec3 v=p-eye;
    float z=dot(v,lookV);
    return vec4(vec2(dot(v,rightV),dot(v,upV))*scale,1.00045*z-.081,z);
}`;
const vert =
  pre +
  project +
  `
layout(location=0) in vec3 pos;
layout(location=1) in uint packedColor;
layout(location=2) in vec3 norm;
layout(location=3) in uint surface;
layout(location=4) in vec4 props;
layout(location=5) in uint bone;
layout(std140) uniform Skeleton {mat4 pose[88];};
uniform bool skin;
out vec3 world,N,base;
out vec4 mat;
flat out int kind;
void main(){
   world=pos; N=norm;
   if(skin){
       mat4 m=pose[bone];
       world=(m*vec4(pos,1)).xyz;
       N=mat3(m)*norm;
   }
   kind=int(surface);
   base=vec3((packedColor>>16u)&255u,(packedColor>>8u)&255u,packedColor&255u)/255.;
   mat=props;
   gl_Position=project(world);
}`;
const frag =
  pre +
  `
uniform bool mirror,skin;
uniform vec3 eye,hot,blade,tip,flash,foe;
uniform float time,power;
uniform vec2 res;
uniform sampler2D water,signs;
in vec3 world,N,base;
in vec4 mat;
flat in int kind;
out vec4 outColor;
float hash(vec2 p){
   vec3 p3=fract(vec3(p.xyx)*vec3(.1031,.1030,.0973));
   p3+=dot(p3,p3.yzx+33.33);
   return fract((p3.x+p3.y)*p3.z);
}
float noise(vec2 p){
   vec2 i=floor(p),f=fract(p); f=f*f*(3.-2.*f);
   return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}
vec3 light(vec3 L, vec3 n, vec3 v,vec3 albedo, float r) {
    vec3 d=normalize(L);
    float h=max(0.,dot(n,normalize(d+v)));
    return (albedo*max(dot(n,d),0.)+.45*pow(h,5.+93.*(1.-r))*(1.-r))/(1.+dot(L,L));
}
void main(){
    if(mirror && world.y<.028) discard;
    vec3 v=normalize(eye-world);
    vec3 n=normalize(N);
    if(dot(v,n)<0.) n=-n;
    float d=distance(world,eye);
    vec3 c=base*base;
    float r=mat.z;
    float glow=0.;
    vec3 col;
    if(kind==2){
        vec2 q=mat.xy*vec2(.91,.70)+mat.w;
        vec2 f=fract(q);
        float a=hash(floor(q)),b=hash(floor(q/vec2(5,3)));
        float w=step(.16,f.x)*step(f.x,.87)*step(.25,f.y)*step(f.y,.79)*step(.48,a+.19*b);
        c=mix(c*(.5+.5*a),b<.18?vec3(1,.32,.073):b>.8?vec3(.46,.79,1):vec3(.066,.37,.59),w);
        glow=w*(.1+.91*a*a)*(.34+.68*b);
    } else if(kind==3||kind==11||kind==15){
        glow=mat.w;
        if(kind==11) glow*=.58+.42*smoothstep(.03,.13,fract(world.y*18.));
    } else if(kind==4){
        vec2 atlas=(clamp(mat.xy,.003,.997)+vec2(mod(mat.w,4.),floor(mat.w/4.)))*.25;
        glow=(texture(signs,atlas).r*3.6+.016+step(.485,abs(mat.x-.5))*.63)*(.86+.14*sin(world.y*107.+time*2.));
    } else if(kind==8){ c=hot; glow=4.; }
    vec3 blue=vec3(.08,.69,1.),red=vec3(1.,.082,.035);
    if(glow>.01) col=c*(glow+.09);
    else {
        float rim=pow(1.-clamp(dot(n,v),0.,1.),3.);
        vec3 l=normalize(vec3(-.7,.65,-.5));
        col=c*(vec3(.19,.24,.35)+max(dot(n,l),0.)*vec3(.76,.93,1.04));
        col+=light(vec3(-8.,3.6,world.z)-world,n,v,c,r)*blue*20.;
        col+=light(vec3(7.9,4.2,world.z)-world,n,v,c,r)*red*17.;
        col+=light(vec3(world.x,3.,8.5)-world,n,v,c,r)*red*26.;
        vec3 ab=tip-blade;
        vec3 closest=blade+ab*clamp(dot(world-blade,ab)/max(dot(ab,ab),.001),0.,1.);
        col+=light(closest-world,n,v,c,r)*hot*1.7;
        col+=light(flash-world,n,v,c,r)*vec3(1.,.3,.06)*power*9.;
        if(skin){
            col+=rim*(.06+.36*(1.-r))*mix(blue,red,smoothstep(-.4,.6,n.x));
            col+=pow(max(0.,dot(reflect(-v,n),l)),24.)*vec3(.48,.78,1.)*(1.-r);
            col+=c*vec3(.21,.14,.13);
        }
    }
    if(kind==1||kind==10){
        vec2 q=world.xz;
        float wet=noise(q*1.7);
        float ripple=noise(q*vec2(9.,51.)+time*.32);
        vec2 uv=gl_FragCoord.xy/res+vec2(.007*(ripple-.5),(.019+.024*wet)*(noise(q*vec2(22.,75.)+time*.26)-.5));
        float sh=exp(-1.1*dot(q-foe.xz,q-foe.xz));
        vec3 reflectCol=texture(water,uv).rgb;
        col=(col*(.26+.46*wet)+reflectCol*reflectCol*(.28+.56*wet)*(.64+.56*ripple))*(1.-.8*sh);
        col+=pow(ripple,10.)*.038;
    }
    float fog=1.-exp(-max(d-7.,0.)*.018);
    vec3 mist=mix(vec3(.021,.062,.105),vec3(.23,.035,.035),smoothstep(.65,1.,-v.z));
    col=mix(col,mist,fog*(glow>1.?.39:.94));
    outColor=vec4(sqrt(max(col,vec3(0.))/(.77+max(col,vec3(0.))*.80)),1.);
}`;
const fxV =
  pre +
  project +
  `
layout(location=0) in vec4 p;
layout(location=1) in vec4 c;
layout(location=2) in vec2 tex;
out vec4 C;
out vec2 uv;
flat out float kind;
void main(){
    C=c; uv=tex; kind=p.w;
    gl_Position=project(p.xyz);
}`;
const fxF =
  pre +
  `
in vec4 C;
in vec2 uv;
flat in float kind;
out vec4 outColor;
void main(){
    float f=kind>=2.?(.12+.87*pow(uv.y,5.)):1.;
    outColor=vec4(C.rgb*C.a*f,1.);
}`;
const fs =
  pre +
  `
out vec2 uv;
void main(){
    uv=vec2((gl_VertexID<<1)&2,gl_VertexID&2);
    gl_Position=vec4(uv*2.-1.,0.,1.);
}`;
const blur =
  pre +
  `
uniform sampler2D img;
uniform vec2 stride;
uniform bool threshold;
in vec2 uv;
out vec4 col;
void main(){
    vec3 c=vec3(0);
    for(int i=-5;i<=5;++i){
        vec3 s=texture(img,uv+float(i)*stride).rgb;
        if(threshold) s=max(vec3(0),s-.49)*1.8;
        c+=s*exp(float(-i*i)*.094)*.175;
    }
    col=vec4(c,1.);
}`;
const finish =
  pre +
  `
uniform sampler2D img,halo;
uniform float hurt,clash;
in vec2 uv;
out vec4 col;
// Limit the filter to high-contrast edges. The HUD is composited later.
float lum(vec3 c){return dot(c, vec3(.25,.6,.15));}
vec3 smoothEdges(){
    vec2 px=1./vec2(textureSize(img,0));
    vec3 center=texture(img,uv).rgb;
    vec3 a=texture(img,uv+px*vec2(-.65,.65)).rgb;
    vec3 b=texture(img,uv+px*.65).rgb;
    vec3 c=texture(img,uv-px*.65).rgb;
    vec3 d=texture(img,uv+px*vec2(.65,-.65)).rgb;
    vec2 slope=vec2(lum(a+b-c-d),lum(a+c-b-d));
    float contrast=length(slope);
    vec2 tangent=vec2(slope.x,-slope.y)*px/(contrast+.04);
    vec3 along=.5*(texture(img,uv+.7*tangent).rgb+texture(img,uv-.7*tangent).rgb);
    return mix(center,mix(along,(a+b+c+d)*.25,.28),smoothstep(.08,.48,contrast)*.84);
}
void main(){
    vec2 xy=uv-.5;
    float r=dot(xy,xy);
    vec3 c=smoothEdges();
    c+=texture(halo,uv).rgb*.95;
    c=(c-.135)*1.075+.13;
    c*=1.07-r*.86;
    c+=vec3(1.,.055,.02)*hurt*r*1.8+vec3(1.,.74,.42)*clash*.20;
    col=vec4(c,1.);
}`;

function atlas() {
  const canvas = document.createElement("canvas");
  canvas.width = 1024;
  canvas.height = 2048;
  const c = canvas.getContext("2d");
  c.fillStyle = "white";
  c.textAlign = "center";
  c.textBaseline = "middle";
  const labels = [
    "夜光街",
    "剣道場",
    "電脳",
    "未来",
    "夜市",
    "電力",
    "新東京",
    "雷神",
    "極光",
    "星",
    "刃",
  ];
  labels.forEach((word, i) => {
    const x = (i % 4) * 256 + 128,
      y = Math.floor(i / 4) * 512;
    c.font = 'bold 134px "Yu Gothic", "Noto Sans CJK JP", sans-serif';
    [...word].forEach((letter, j) => {
      c.fillText(letter, x, y + 25 + (420 * (j + 0.5)) / word.length, 210);
    });
    c.font = "bold 21px monospace";
    c.fillText("KS  //  0" + i, x, y + 478);
  });
  return canvas;
}

export function renderer(canvas, w) {
  const coarse = matchMedia("(pointer: coarse)");
  const g = canvas.getContext("webgl2", {
    alpha: false,
    antialias: false,
    powerPreference: "high-performance",
  });
  if (!g) throw Error("Enable WebGL 2 and hardware acceleration, then refresh.");
  const glProgram = (vs, fs) => {
    const p = g.createProgram();
    for (const [type, source] of [
      [g.VERTEX_SHADER, vs],
      [g.FRAGMENT_SHADER, fs],
    ]) {
      const shader = g.createShader(type);
      g.shaderSource(shader, source);
      g.compileShader(shader);
      if (!g.getShaderParameter(shader, g.COMPILE_STATUS)) throw Error(g.getShaderInfoLog(shader));
      g.attachShader(p, shader);
    }
    g.linkProgram(p);
    if (!g.getProgramParameter(p, g.LINK_STATUS)) throw Error(g.getProgramInfoLog(p));
    const u = {};
    for (let i = 0; i < g.getProgramParameter(p, g.ACTIVE_UNIFORMS); i++) {
      const name = g.getActiveUniform(p, i).name;
      u[name] = g.getUniformLocation(p, name);
    }
    return { p, u };
  };
  const scene = glProgram(vert, frag),
    fx = glProgram(fxV, fxF),
    glow = glProgram(fs, blur),
    end = glProgram(fs, finish);
  const layout = Array.from(new Uint32Array(w.memory.buffer, w.layout(), 10));
  const vao = (data, stride, attrs) => {
    const a = g.createVertexArray(),
      b = g.createBuffer();
    g.bindVertexArray(a);
    g.bindBuffer(g.ARRAY_BUFFER, b);
    if (data) g.bufferData(g.ARRAY_BUFFER, data, g.STATIC_DRAW);
    attrs.forEach(([n, offset], i) => {
      g.enableVertexAttribArray(i);
      if (n < 0) g.vertexAttribIPointer(i, 1, g.UNSIGNED_INT, stride, offset);
      else g.vertexAttribPointer(i, n, g.FLOAT, false, stride, offset);
    });
    return { a, b };
  };
  const mesh = (i) =>
    vao(new Uint8Array(w.memory.buffer, layout[i], layout[i + 1] * 64), 64, [
      [3, 0],
      [-1, 12],
      [3, 16],
      [-1, 28],
      [4, 32],
      [-1, 60],
    ]);
  const city = mesh(0),
    actors = mesh(2),
    rain = vao(null, 40, [
      [4, 0],
      [4, 16],
      [2, 32],
    ]);
  const poses = g.createBuffer();
  g.bindBufferBase(g.UNIFORM_BUFFER, 0, poses);
  g.uniformBlockBinding(scene.p, g.getUniformBlockIndex(scene.p, "Skeleton"), 0);
  function texture() {
    const tex = g.createTexture();
    g.bindTexture(g.TEXTURE_2D, tex);
    for (const p of [g.TEXTURE_MIN_FILTER, g.TEXTURE_MAG_FILTER])
      g.texParameteri(g.TEXTURE_2D, p, g.LINEAR);
    for (const p of [g.TEXTURE_WRAP_S, g.TEXTURE_WRAP_T])
      g.texParameteri(g.TEXTURE_2D, p, g.CLAMP_TO_EDGE);
    return tex;
  }
  const signs = texture();
  g.texImage2D(g.TEXTURE_2D, 0, g.RGBA, g.RGBA, g.UNSIGNED_BYTE, atlas());
  g.generateMipmap(g.TEXTURE_2D);
  g.texParameteri(g.TEXTURE_2D, g.TEXTURE_MIN_FILTER, g.LINEAR_MIPMAP_LINEAR);
  const targets = [1, 2, 4, 4].map((div) => ({
    div,
    t: texture(),
    f: g.createFramebuffer(),
    d: div <= 2 ? g.createRenderbuffer() : null,
  }));
  function resize(width, height) {
    if (canvas.width === width && canvas.height === height && targets[0].width) return;
    canvas.width = width;
    canvas.height = height;
    for (const o of targets) {
      const x = Math.ceil(width / o.div),
        y = Math.ceil(height / o.div);
      o.width = x;
      o.height = y;
      g.bindTexture(g.TEXTURE_2D, o.t);
      g.texImage2D(g.TEXTURE_2D, 0, g.RGBA8, x, y, 0, g.RGBA, g.UNSIGNED_BYTE, null);
      g.bindFramebuffer(g.FRAMEBUFFER, o.f);
      g.framebufferTexture2D(g.FRAMEBUFFER, g.COLOR_ATTACHMENT0, g.TEXTURE_2D, o.t, 0);
      if (o.d) {
        g.bindRenderbuffer(g.RENDERBUFFER, o.d);
        g.renderbufferStorage(g.RENDERBUFFER, g.DEPTH_COMPONENT24, x, y);
        g.framebufferRenderbuffer(g.FRAMEBUFFER, g.DEPTH_ATTACHMENT, g.RENDERBUFFER, o.d);
      }
      if (g.checkFramebufferStatus(g.FRAMEBUFFER) !== g.FRAMEBUFFER_COMPLETE)
        throw Error("WebGL framebuffer setup failed");
    }
  }
  function target(o) {
    g.bindFramebuffer(g.FRAMEBUFFER, o?.f ?? null);
    g.viewport(0, 0, o?.width ?? canvas.width, o?.height ?? canvas.height);
  }
  function use(loc, idx, tex) {
    g.activeTexture(g.TEXTURE0 + idx);
    g.bindTexture(g.TEXTURE_2D, tex);
    g.uniform1i(loc, idx);
  }
  function draw(title, t, s, quality) {
    const factor = Math.min(devicePixelRatio, coarse.matches ? 1.5 : Infinity, Math.sqrt((quality * 1.65e6) / (innerWidth * innerHeight)));
    resize(Math.max(2, Math.round(innerWidth * factor)), Math.max(2, Math.round(innerHeight * factor)));
    const aspect = canvas.width / canvas.height;
    const fp = w.frame(+title, t, aspect),
      buf = w.memory.buffer;
    const [fxp, count, lp] = new Uint32Array(buf, fp, 3);
    const cam = new Float32Array(buf, layout[9], 13),
      lights = new Float32Array(buf, lp, 13);
    const scale = 1 / Math.tan(cam[12] / 2);
    const camera = (u, mirror) => {
      g.uniform3fv(u.eye, cam, 0, 3);
      g.uniform3fv(u.rightV, cam, 3, 3);
      g.uniform3fv(u.upV, cam, 6, 3);
      g.uniform3fv(u.lookV, cam, 9, 3);
      g.uniform2f(u.scale, scale / aspect, scale);
      g.uniform1i(u.mirror, mirror);
    };
    g.bindBuffer(g.UNIFORM_BUFFER, poses);
    g.bufferData(g.UNIFORM_BUFFER, new Float32Array(buf, layout[8], 88 * 16), g.DYNAMIC_DRAW);
    g.enable(g.DEPTH_TEST);
    g.useProgram(scene.p);
    let u = scene.u;
    g.uniform1f(u.time, t);
    g.uniform1f(u.power, lights[12]);
    g.uniform3f(u.foe, s[31], 0, s[32]);
    for (const [i, k] of ["hot", "blade", "tip", "flash"].entries()) g.uniform3fv(u[k], lights, 3 * i, 3);
    use(u.signs, 1, signs);
    for (const mirror of [1, 0]) {
      const dst = targets[mirror];
      target(dst);
      g.clearColor(0.066, 0.112, 0.187, 1);
      g.clear(g.COLOR_BUFFER_BIT | g.DEPTH_BUFFER_BIT);
      camera(u, mirror);
      g.uniform2f(u.res, dst.width, dst.height);
      use(u.water, 0, mirror ? signs : targets[1].t);
      g.uniform1i(u.skin, 0);
      g.bindVertexArray(city.a);
      g.drawArrays(g.TRIANGLES, 0, layout[1]);
      g.uniform1i(u.skin, 1);
      g.bindVertexArray(actors.a);
      if (!title) g.drawArrays(g.TRIANGLES, 0, layout[4]);
      const j = 4 + s[0];
      g.drawArrays(g.TRIANGLES, layout[j], layout[j + 1] - layout[j]);
    }
    g.useProgram(fx.p);
    camera(fx.u, 0);
    g.bindVertexArray(rain.a);
    g.bindBuffer(g.ARRAY_BUFFER, rain.b);
    g.bufferData(g.ARRAY_BUFFER, new Uint8Array(buf, fxp, count * 40), g.STREAM_DRAW);
    g.depthMask(false);
    g.enable(g.BLEND);
    g.blendFunc(g.ONE, g.ONE);
    g.drawArrays(g.TRIANGLES, 0, count);
    g.depthMask(true);
    g.disable(g.BLEND);
    g.disable(g.DEPTH_TEST);
    g.bindVertexArray(null);
    g.useProgram(glow.p);
    u = glow.u;
    for (const axis of [0, 1]) {
      target(targets[2 + axis]);
      use(u.img, 0, targets[axis * 2].t);
      g.uniform1i(u.threshold, 1 - axis);
      g.uniform2f(u.stride, (1 - axis) / targets[2].width, axis / targets[2].height);
      g.drawArrays(g.TRIANGLES, 0, 3);
    }
    target(null);
    g.useProgram(end.p);
    u = end.u;
    use(u.img, 0, targets[0].t);
    use(u.halo, 1, targets[3].t);
    g.uniform1f(u.hurt, Math.max(0, 1 - s[21] / 360));
    g.uniform1f(u.clash, Math.max(0, 1 - s[22] / 110));
    g.drawArrays(g.TRIANGLES, 0, 3);
  }
  return draw;
}
