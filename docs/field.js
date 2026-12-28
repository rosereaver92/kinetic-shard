"use strict";
const byId=id=>document.getElementById(id);
const video=byId("film");
const jump=[...document.querySelectorAll(".chapters button")];
for(const button of jump){
    button.addEventListener("click",()=>{
        video.currentTime=Number(button.dataset.time);
        void video.play().catch(()=>video.focus());
    });
}
video.addEventListener("timeupdate",()=>{
    jump.forEach((b,i)=>{
        const t=video.currentTime;
        const active=t>=Number(b.dataset.time)-.02 && (i+1===jump.length || t<Number(jump[i+1].dataset.time)-.02);
        b.classList.toggle("current",active);
        b.setAttribute("aria-pressed",String(active));
    });
});
const reveal=byId("reveal");
reveal.addEventListener("input",()=>{
    reveal.parentElement.style.setProperty("--wipe",reveal.value+"%");
    reveal.setAttribute("aria-valuetext",reveal.value+" percent ray traced");
});

const pick=byId("run"),scrub=byId("scrub"),graph=byId("graph");
const runs=window.KineticRuns;
for(const [i,entry] of runs.entries()){
    pick.add(new Option(entry.label,String(i)));
}
let focusRun=runs[0];
function refresh(){
    focusRun=runs[+pick.value];
    const {points,stamp:s}=focusRun;
    const gpu=s.durations_ms.gpu_ms;
    const numbers=[
        ["Median GPU",gpu.p50.toFixed(2)+" ms",false],
        ["GPU at p95",gpu.p95.toFixed(2)+" ms",!s.base_p95_pass],
        ["GPU at p99",gpu.p99.toFixed(2)+" ms",!s.base_p99_pass],
        ["Over 8.33 ms",s.over_limit+" / "+gpu.n,s.over_limit>0],
    ];
    const output=byId("metrics");
    output.replaceChildren();
    for(const [key,value,warn] of numbers){
        const div=document.createElement("div");
        const title=document.createElement("span");
        const valueText=document.createElement("b");
        title.textContent=key;
        valueText.textContent=value;
        if(warn)valueText.classList.add("warn");
        div.append(title,valueText);
        output.append(div);
    }
    byId("raw").href="docs/captures/"+s.capture;
    let message=s.presentation?.[0]?.display_change_hz!=null?
        "PresentMon measured "+s.presentation[0].display_change_hz.toFixed(2)+" display changes/s in a composed window.":
        "Offscreen run. The GPU clock measures the graphics queue through the final game pass.";
    if(s.callback_ms)message+=" Interpolation and the two HUD callbacks are timed separately.";
    if(s.async_frames_including_warmup!==undefined)message+=" Including warm-up, "+
        s.async_frames_including_warmup+" frames used async and "+s.inline_frames_including_warmup+" used direct.";
    byId("caption").textContent=message+" The chart excludes "+s.warmup+" warm-up frames.";
    scrub.max=points.length-1;
    let worst=0;
    for(let i=1;i<points.length;i++)if(points[i][1]>points[worst][1])worst=i;
    scrub.value=worst;
    render();
}
function render(){
    const ctx=graph.getContext("2d");
    const {points,stamp:s}=focusRun;
    const w=graph.clientWidth,h=graph.clientHeight,dpr=Math.min(window.devicePixelRatio || 1,2);
    if(w<2||h<2)return;
    graph.width=Math.floor(w*dpr);graph.height=Math.floor(h*dpr);
    ctx.scale(dpr,dpr);
    const top=25,left=44,bottom=h-28,end=w-15;
    const maxY=Math.max(12,Math.ceil(s.durations_ms.gpu_ms.max/5)*5);
    const x=i=>left+i*(end-left)/(points.length-1);
    const y=v=>bottom-v*(bottom-top)/maxY;
    ctx.font="12px Consolas, monospace";
    ctx.textBaseline="middle";
    function line(x1,y1,x2,y2,color){
        ctx.strokeStyle=color;ctx.beginPath();
        ctx.moveTo(x1,y1);ctx.lineTo(x2,y2);ctx.stroke();
    }
    ctx.lineWidth=1;
    for(const height of [0,maxY/2,maxY]){
        line(left,y(height),end,y(height),"#28394a");
        ctx.fillStyle="#a9bac8";ctx.textAlign="right";
        ctx.fillText(height.toFixed(1),left-7,y(height));
    }
    const limit=s.gpu_limit_ms;
    const p=scrub.valueAsNumber;
    ctx.lineWidth=1;
    // Keep individual spikes even when more than one sample maps to a column.
    for(let i=0;i<points.length;i++){
        const v=points[i][1];
        line(x(i),bottom,x(i),y(Math.min(limit,v)),"#428999");
        if(v>limit)line(x(i),y(limit),x(i),y(v),"#ff6949");
    }
    ctx.setLineDash([6,5]);
    line(left,y(limit),end,y(limit),"#ffb692");
    ctx.setLineDash([]);
    ctx.fillStyle="#0e1620";ctx.fillRect(end-85,y(limit)-15,85,14);
    ctx.fillStyle="#ffb692";ctx.fillText("8.33 ms",end-5,y(limit)-8);
    ctx.fillStyle="#acc3d4";ctx.textAlign="left";
    ctx.fillText("FRAME "+points[0][0],left,bottom+15);ctx.textAlign="right";
    ctx.fillText(String(points.at(-1)[0]),end,bottom+15);
    const [frame,value,rays,scale,actors]=points[p];
    line(x(p),top,x(p),bottom,"white");
    ctx.beginPath();ctx.arc(x(p),y(value),4,0,Math.PI*2);ctx.fillStyle="#fff";ctx.fill();
    const text="Frame "+frame+"    /    GPU "+value.toFixed(2)+" ms    /    DXR "+rays.toFixed(2)+
        " ms    /    upscale "+scale.toFixed(2)+" ms    /    actors + TLAS + wait "+actors.toFixed(2)+" ms";
    byId("detail").textContent=text;
    scrub.setAttribute("aria-valuetext",text);
}
pick.addEventListener("change",refresh);
scrub.addEventListener("input",render);
const observer=new ResizeObserver(render);
observer.observe(graph);
refresh();
