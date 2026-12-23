// SPDX-License-Identifier: GPL-3.0-or-later
// All coordinates and drawing order come from WarpU. Browser font metrics
// replace the unavailable console system font and GPU backend.
function renderer(canvas,memory) {
  const ctx=canvas.getContext("2d");
  const color=n=>"#"+(n&0xffffff).toString(16).padStart(6,"0");
  const text=p=>{
    const a=new Uint8Array(memory().buffer);
    return decoder.decode(a.subarray(p,a.indexOf(0,p)));
  };
  function font(size) { ctx.font=size+'px "DejaVu Sans",Arial,sans-serif'; }
  function measure(line) { return Math.ceil(ctx.measureText(line).width); }
  function fit(line,max) {
    if (measure(line)<=max) return line;
    const glyphs=Array.from(line);
    let lo=0, hi=glyphs.length;
    while(lo<hi) {
      const mid=Math.ceil((lo+hi)/2);
      if (measure(glyphs.slice(0,mid).join(""))>max) hi=mid-1;
      else lo=mid;
    }
    return glyphs.slice(0,lo).join("");
  }
  let labels=[];
  return {
    text,
    begin(){ctx.clearRect(0,0,canvas.width,canvas.height);labels=[];},
    end(){canvas.setAttribute("aria-label",labels.join(" · "));},
    width(size,p){ font(size); return measure(text(p)); },
    fit(size,w,p){font(size); return encoder.encode(fit(text(p),w)).length;},
    box(x,y,w,h,r,c) {
      if(w<=0||h<=0) return;
      ctx.fillStyle=color(c);
      if (r>0 && ctx.roundRect) {
        ctx.beginPath(); ctx.roundRect(x,y,w,h,r); ctx.fill();
      } else ctx.fillRect(x,y,w,h);
    },
    image(x,y,w,h,p) {
      const a=new Uint8ClampedArray(memory().buffer,p,w*h*4);
      ctx.putImageData(new ImageData(a,w,h),x,y);
    },
    label(x,y,size,w,c,p) {
      if (w<=0 || size<=0) return;
      font(size);
      let line=text(p);
      if (measure(line)>w) line=fit(line,w-measure("…"))+"…";
      labels.push(line);
      if (c&0x1000000) {
        ctx.strokeStyle="#ffffffeb"; ctx.lineWidth=4; ctx.lineJoin="round";
        ctx.strokeText(line,x,y,w);
      }
      ctx.fillStyle=color(c); ctx.fillText(line,x,y,w);
    }
  };
}
