// Full-panel drawing for the 2.06-inch AMOLED, in native rotated coordinates.
static void panelBox(lv_draw_ctx_t* ctx,int x,int y,int w,int h,uint32_t fill,uint32_t edge,int radius=8){
  lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);d.radius=radius;d.bg_color=color(fill);d.border_color=color(edge);d.border_width=1;
  lv_area_t a{lv_coord_t(x),lv_coord_t(y),lv_coord_t(x+w-1),lv_coord_t(y+h-1)};lv_draw_rect(ctx,&d,&a);
}
static void panelText(lv_draw_ctx_t* ctx,const char* text,int x,int y,int w,const lv_font_t* font,uint32_t ink){
  lv_draw_label_dsc_t d;lv_draw_label_dsc_init(&d);d.color=color(ink);d.font=font;d.align=LV_TEXT_ALIGN_CENTER;
  lv_area_t a{lv_coord_t(x),lv_coord_t(y),lv_coord_t(x+w-1),lv_coord_t(y+font->line_height*2)};lv_draw_label(ctx,&d,&a,text,nullptr);
}
static void panelLogo(lv_draw_ctx_t* ctx,const lv_img_dsc_t* logo,int cx,int y,int zoom=256){
  if(!logo||!logo->data)return;
  // Indexed artwork uses its native pixels; LVGL cannot zoom indexed images.
  lv_draw_img_dsc_t d;lv_draw_img_dsc_init(&d);d.zoom=zoom;d.pivot={0,0};const int x=cx-int(logo->header.w)*zoom/512;
  lv_area_t a{lv_coord_t(x),lv_coord_t(y),lv_coord_t(x+logo->header.w-1),lv_coord_t(y+logo->header.h-1)};lv_draw_img(ctx,&d,&a,logo);
}
#ifdef LITE_RECT_RADAR
// Theme logo as a radar watermark. The 240 px artwork is tiny and indexed (LVGL cannot zoom it), so a
// 2x or 3x true-colour copy is built in PSRAM once per theme change, nearest-neighbour like the clock art.
static uint8_t* radarWatermarkRow=nullptr; // C6 only: scratch for the row-by-row enlarged draw
#ifndef BOARD_WAVESHARE_147C6
static const lv_img_dsc_t* radarWatermark(unsigned theme,unsigned& scale){
  scale=1;
  static unsigned built=~0u;static lv_img_dsc_t big;static uint8_t* pixels=nullptr;static const lv_img_dsc_t* result=nullptr;
  if(built==theme)return result;
  built=theme;result=nullptr;free(pixels);pixels=nullptr;
  const lv_img_dsc_t* src=radarLogo(theme);
  // The personal theme has a larger clock logo (48-72 px): draw that as-is, since enlarging the 28 px one looks blocky.
  const bool personal=theme==dragon::PersonalThemeId&&personalThemeLogo(true);
  if(personal)src=personalThemeLogo(true);
  if(!src||!src->data||!src->header.w||!src->header.h)return nullptr;
  const unsigned w=src->header.w,h=src->header.h,largest=w>h?w:h;
  unsigned k=120/largest;if(k>3)k=3;
  if(personal)k=1;
  result=src;if(k<2)return result;
  const auto cf=src->header.cf;const bool trueAlpha=cf==LV_IMG_CF_TRUE_COLOR_ALPHA;
  const unsigned bits=cf==LV_IMG_CF_INDEXED_1BIT?1:cf==LV_IMG_CF_INDEXED_2BIT?2:cf==LV_IMG_CF_INDEXED_4BIT?4:cf==LV_IMG_CF_INDEXED_8BIT?8:0;
  if(!trueAlpha&&!bits)return result;
  pixels=(uint8_t*)ps_malloc(size_t(w)*k*h*k*3);if(!pixels)return result;
  const uint8_t* data=(const uint8_t*)src->data;
  const unsigned palette=bits?(1u<<bits)*4:0,stride=bits?(w*bits+7)/8:0;
  for(unsigned y=0;y<h*k;++y)for(unsigned x=0;x<w*k;++x){
    const unsigned sx=x/k,sy=y/k;uint8_t* dst=pixels+(size_t(y)*w*k+x)*3;
    if(trueAlpha)memcpy(dst,data+(size_t(sy)*w+sx)*3,3);
    else{const unsigned bit=sx*bits,index=(data[palette+sy*stride+bit/8]>>(8-bits-bit%8))&((1u<<bits)-1);
      const uint8_t* rgba=data+index*4;lv_color_t pixel=lv_color_make(rgba[2],rgba[1],rgba[0]);memcpy(dst,&pixel,2);dst[2]=rgba[3];}
  }
  big={};big.header.cf=LV_IMG_CF_TRUE_COLOR_ALPHA;big.header.w=w*k;big.header.h=h*k;big.data_size=w*k*h*k*3;big.data=pixels;
  result=&big;return result;
}
#else
// No PSRAM: decode the small logo once (a few KB through the registered decoder), then draw it 2x-3x one row at a time.
static const lv_img_dsc_t* radarWatermark(unsigned theme,unsigned& scale){
  static unsigned built=~0u,factor=1;static lv_img_dsc_t small;static uint8_t* pixels=nullptr;static const lv_img_dsc_t* result=nullptr;
  if(built==theme){scale=factor;return result;}
  built=theme;result=nullptr;factor=1;scale=1;free(pixels);pixels=nullptr;free(radarWatermarkRow);radarWatermarkRow=nullptr;
  const lv_img_dsc_t* src=radarLogo(theme);
  // The personal theme has a larger clock logo (48-72 px): draw that as-is, since enlarging the 28 px one looks blocky.
  const bool personal=theme==dragon::PersonalThemeId&&personalThemeLogo(true);
  if(personal)src=personalThemeLogo(true);
  if(!src||!src->data||!src->header.w||!src->header.h)return nullptr;
  const unsigned w=src->header.w,h=src->header.h,largest=w>h?w:h;
  unsigned want=120/largest;if(want>3)want=3;if(want<1)want=1;
  if(personal)want=1;
  if(src->header.cf==LV_IMG_CF_TRUE_COLOR_ALPHA)result=src;
  else{
    lv_img_decoder_dsc_t dsc;
    if(lv_img_decoder_open(&dsc,src,lv_color_black(),0)!=LV_RES_OK)return nullptr;
    pixels=(uint8_t*)malloc(size_t(w)*h*3);
    bool ok=pixels!=nullptr;
    for(unsigned y=0;ok&&y<h;++y)ok=lv_img_decoder_read_line(&dsc,0,y,w,pixels+size_t(y)*w*3)==LV_RES_OK;
    lv_img_decoder_close(&dsc);
    if(!ok){free(pixels);pixels=nullptr;return nullptr;}
    small={};small.header.cf=LV_IMG_CF_TRUE_COLOR_ALPHA;small.header.w=w;small.header.h=h;small.data_size=w*h*3;small.data=pixels;result=&small;
  }
  if(want>=2){radarWatermarkRow=(uint8_t*)malloc(size_t(w)*want*want*3);if(radarWatermarkRow)factor=want;}
  scale=factor;return result;
}
#endif
// Draws the watermark with its top-left corner at (x,y). Enlarged copies are drawn as k-row strips.
static void radarDrawWatermark(lv_draw_ctx_t* ctx,const lv_img_dsc_t* art,unsigned k,int x,int y){
  lv_draw_img_dsc_t d;lv_draw_img_dsc_init(&d);d.opa=LV_OPA_COVER;
  const unsigned w=art->header.w,h=art->header.h;
  if(k<2||!radarWatermarkRow){lv_area_t a{lv_coord_t(x),lv_coord_t(y),lv_coord_t(x+w-1),lv_coord_t(y+h-1)};lv_draw_img(ctx,&d,&a,art);return;}
  static lv_img_dsc_t strip;strip={};strip.header.cf=LV_IMG_CF_TRUE_COLOR_ALPHA;strip.header.w=w*k;strip.header.h=k;strip.data_size=w*k*k*3;strip.data=radarWatermarkRow;
  const auto* clip=ctx->clip_area;const uint8_t* data=(const uint8_t*)art->data;
  for(unsigned sy=0;sy<h;++sy){
    const int top=y+int(sy*k);if(top+int(k)-1<clip->y1||top>clip->y2)continue;
    const uint8_t* line=data+size_t(sy)*w*3;
    for(unsigned sx=0;sx<w;++sx)for(unsigned c=0;c<k;++c)memcpy(radarWatermarkRow+size_t(sx*k+c)*3,line+size_t(sx)*3,3);
    for(unsigned r=1;r<k;++r)memcpy(radarWatermarkRow+size_t(r)*w*k*3,radarWatermarkRow,size_t(w)*k*3);
    lv_area_t a{lv_coord_t(x),lv_coord_t(top),lv_coord_t(x+w*k-1),lv_coord_t(top+k-1)};
    lv_img_cache_invalidate_src(&strip);lv_draw_img(ctx,&d,&a,&strip);
  }
}
#endif
static void rectangularRadarField(lv_draw_ctx_t* ctx,uint32_t now){
  const auto& p=radarPalette(radarTheme);const int w=lv_disp_get_hor_res(nullptr),h=lv_disp_get_ver_res(nullptr);
  panelBox(ctx,0,0,w,h,p.bottom,p.bottom,0);
  const auto b=dragon::rectangularRadarField(w,h);
  panelBox(ctx,b.x-6,b.y-6,b.w+12,b.h+12,p.top,p.ring);
#ifdef LITE_RECT_RADAR
  unsigned wmScale=1;
  if(const auto* art=radarWatermark(radarTheme,wmScale)){
    const int ax=b.x+(b.w-int(art->header.w*wmScale))/2,ay=b.y+(b.h-int(art->header.h*wmScale))/2;
    radarDrawWatermark(ctx,art,wmScale,ax,ay);
  }
#endif
  for(int i=1;i<6;++i){int x=b.x+i*b.w/6,y=b.y+i*b.h/6;line(ctx,x,b.y,x,b.y+b.h,p.grid,1,180);line(ctx,b.x,y,b.x+b.w,y,p.grid,1,180);}
#ifdef LITE_RECT_RADAR
  // Rotating sweep that runs out to the edge of the box, like the clock hands (true angles).
  {
    const int rcx=b.x+b.w/2,rcy=b.y+b.h/2;const float turn=(radarSweepAt%6000)/6000.f;
    for(int i=16;i>=0;--i){auto tip=dragon::rectangularRay(turn-i*.008f,rcx,rcy,b.w/2,b.h/2);line(ctx,rcx,rcy,tip.x,tip.y,p.sweep,i?1:2,i?(17-i)*9:220);}
  }
#else
  const int sweep=b.x+int((radarSweepAt%6000)*b.w/6000);
  const unsigned style=radarTheme==dragon::PersonalThemeId?personalTheme().sweep:0;
  if(style==2){for(int i=12;i>=0;--i)if(sweep-i*5>=b.x)disc(ctx,sweep-i*5,b.y+b.h/2,3,i?p.grid:p.sweep);}
  else{
    for(int i=18;i>=0;--i)if(sweep-i>=b.x)line(ctx,sweep-i,b.y,sweep-i,b.y+b.h,p.sweep,1,(19-i)*5);
    line(ctx,sweep,b.y,sweep,b.y+b.h,p.sweep,2,200);
    if(style==1){const int second=b.x+b.w-(sweep-b.x);line(ctx,second,b.y,second,b.y+b.h,personalTheme().secondary,2,200);}
  }
#endif
  const int cx=b.x+b.w/2,cy=b.y+b.h/2;
  line(ctx,cx-6,cy,cx+6,cy,p.text);line(ctx,cx,cy-6,cx,cy+6,p.text);
  (void)now;
}
