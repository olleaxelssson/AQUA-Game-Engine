$input v_uv
#include <bgfx_shader.sh>
// HDR scene (s_tex0) plus bloom (s_tex1 scaled by u_post.y), exposure u_post.z, ACES fit, sRGB gamma.
// Alpha carries luma for FXAA.
SAMPLER2D(s_tex0,0);
SAMPLER2D(s_tex1,1);
SAMPLER2D(s_visible,2); // One pixel, from fs_adapt.
uniform vec4 u_grade; // contrast, saturation, vignette, how much the exposure follows the picture
uniform vec4 u_gradeTint;
uniform vec4 u_screen;   // x big pixels from top to bottom, y width / height, z how much of an old television
uniform vec4 u_split[2]; // Colors of the dark and the bright parts
uniform vec4 u_white[3]; // White balance: columns
uniform vec4 u_texel; // z: 1 red, 2 green or 3 blue is hard to see for this player, w: fs_sharp comes after this, and adds the noise
#include "noisy.sh"
uniform vec4 u_ink;  // x steps of light. 0: as it is
// What the eye does not see of a color goes to those that it does. How it sees: Machado, Oliveira and Fernandes (2009). The step after
// that: Fidaner, Lin and Ozguven (2005). Both of linear light.
vec3 helped(vec3 c){
    vec3 seen=u_texel.z<1.5?vec3(dot(c,vec3(0.152286,1.052583,-0.204868)),dot(c,vec3(0.114503,0.786281,0.099216)),dot(c,vec3(-0.003882,-0.048116,1.051998)))
             :u_texel.z<2.5?vec3(dot(c,vec3(0.367322,0.860646,-0.227968)),dot(c,vec3(0.280085,0.672501,0.047413)),dot(c,vec3(-0.011820,0.042940,0.968881)))
             :vec3(dot(c,vec3(1.255528,-0.076749,-0.178779)),dot(c,vec3(-0.078411,0.930809,0.147602)),dot(c,vec3(0.004733,0.691367,0.303900)));
    vec3 lost=c-seen;
    return saturate(c+(u_texel.z<2.5?vec3(0.0,0.7*lost.r+lost.g,0.7*lost.r+lost.b):vec3(lost.r+0.7*lost.b,lost.g+0.7*lost.b,0.0)));
}
// The curve of film with its colors: Stephen Hill's fit of ACES, MIT License, https://github.com/TheRealMJP/BakingLab, see ThirdParty/ShaderParts/LICENSE.
vec3 richFilm(vec3 c){
    c=vec3(dot(c,vec3(0.59719,0.35458,0.04823)),dot(c,vec3(0.07600,0.90834,0.01566)),dot(c,vec3(0.02840,0.13383,0.83777)))*2.0;
    c=(c*(c+0.0245786)-0.000090537)/(c*(0.983729*c+0.4329510)+0.238081);
    return vec3(dot(c,vec3(1.60475,-0.53108,-0.07367)),dot(c,vec3(-0.10208,1.10813,-0.00605)),dot(c,vec3(-0.00327,-0.07276,1.07602)));
}
// From O3DE, ColorGradeShadowsMidtonesHighlights, MIT, Copyright (c) Contributors to the Open 3D Engine Project. See Docs/Borrowed-code.md.
vec3 split(vec3 c){
    float light=dot(c,vec3(0.2126,0.7152,0.0722));
    float shadows=1.0-smoothstep(0.0,0.3,light),highlights=smoothstep(0.55,1.0,light);
    return c*u_split[0].rgb*shadows+c*(1.0-shadows-highlights)+c*u_split[1].rgb*highlights;
}
void main(){
    if(u_post.w>0.5&&u_post.w<1.5){ // Debug view: already display values.
        vec3 plain=saturate(texture2D(s_tex0,v_uv).rgb);
        gl_FragColor=vec4(plain,dot(plain,vec3(0.299,0.587,0.114)));
        return;
    }
    // From Acid, Crt.frag and Pixel.frag, MIT, Copyright (c) Matthew Albrecht. See Docs/Borrowed-code.md.
    vec2 at=v_uv;
    if(u_screen.z>0.0){
        vec2 d=abs(0.5-at);
        d*=d;
        at.x=(at.x-0.5)*(1.0+d.y*u_screen.z*0.25)+0.5;
        at.y=(at.y-0.5)*(1.0+d.x*u_screen.z*0.25*u_screen.y)+0.5;
    }
    vec2 glass=at;
    if(u_screen.x>0.5){
        vec2 count=vec2(floor(u_screen.x*u_screen.y+0.5),u_screen.x);
        at=(floor(at*count)+0.5)/count;
    }
    vec3 seen=texture2D(s_tex0,at).rgb;
    vec2 out_=at-0.5;
    if(u_film.y>0.0){
        vec2 part=out_*dot(out_,out_)*u_film.y*0.06;
        seen.r=texture2D(s_tex0,at-part).r,seen.b=texture2D(s_tex0,at+part).b;
    }
    if(u_film.z>0.0){ // Bright light goes back and forth between the glasses of a lens, and shows on the other side of the middle.
        vec3 ghosts=texture2D(s_tex1,0.5-out_*0.45).rgb*vec3(1.0,0.75,0.45)+texture2D(s_tex1,0.5-out_*0.8).rgb*vec3(0.5,0.9,1.0)+texture2D(s_tex1,0.5-out_*1.6).rgb*vec3(0.7,0.5,1.0)+texture2D(s_tex1,0.5+out_*0.3).rgb*vec3(0.4,1.0,0.6);
        seen+=ghosts*u_film.z*0.12*(1.0-smoothstep(0.3,0.75,length(out_)));
    }
    vec3 x=(seen+texture2D(s_tex1,at).rgb*u_post.y)*u_post.z;
    if(u_grade.w>0.0) x*=pow(clamp(0.16/max(texture2DLod(s_visible,vec2(0.5,0.5),0.0).r,0.0001),0.1,10.0),u_grade.w);
    x=max(u_white[0].rgb*x.r+u_white[1].rgb*x.g+u_white[2].rgb*x.b,vec3_splat(0.0));
    x=split(x);
    if(u_post.w<0.5) x=saturate((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14)); // Narkowicz ACES approximation. A 2D level keeps its colors.
    else if(u_post.w>3.5) x=richFilm(x);
    else if(u_post.w>2.5) {x*=2.0;x=x*(1.0+x/64.0)/(1.0+x);} // Reinhard: 4 is white.
    x=saturate(x);
    vec3 c=pow(x,vec3_splat(1.0/2.2));
    c=mix(vec3_splat(dot(c,vec3(0.299,0.587,0.114))),c,u_grade.y)*u_gradeTint.rgb;
    if(u_ink.x>0.5){
        float light=dot(c,vec3(0.299,0.587,0.114)),step_=light*u_ink.x,whole=floor(step_);
        c*=(whole+smoothstep(0.42,0.58,step_-whole)+0.15)/u_ink.x/max(light,0.001);
    }
    c=(c-0.5)*u_grade.x+0.5;
    c=saturate(c*(1.0-u_grade.z*smoothstep(0.25,0.75,length(v_uv-0.5))));
    if(u_screen.z>0.0){
        c=saturate(c+sin(glass.y*6.283185*(u_screen.x>0.5?u_screen.x:min(240.0,floor(float(textureSize(s_tex0,0).y)/4.0))))*0.12*u_screen.z);
        if(glass.x<0.0||glass.x>1.0||glass.y<0.0||glass.y>1.0) c=vec3_splat(0.0);
    }
    if(u_texel.w<0.5) c=noisy(c,gl_FragCoord.xy);
    if(u_texel.z>0.5) c=pow(helped(pow(c,vec3_splat(2.2))),vec3_splat(1.0/2.2));
    gl_FragColor=vec4(c,dot(c,vec3(0.299,0.587,0.114)));
}
