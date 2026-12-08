#include "app.h"
#include "badusb.h"
#include "radar_interaction.h"
#include "radar_colors.h"
#include "radar_layout.h"
#include <lvgl.h>
#include <math.h>
#include <esp_heap_caps.h>
#define S(v) (((v)*SCREEN_RES+((v)>=0?180:-180))/360)
#define FCALLOUT (&lv_font_montserrat_12)
extern void scr_lvgl_init();
#include "radar_theme_catalog.h"
#include <Preferences.h>
static constexpr int CENTER=SCREEN_RES/2;
static unsigned radarTheme=1;
static Preferences litePrefs;
static bool prefsReady=false,themeDirty=false;
static uint32_t themeChangedAt=0;
static constexpr bool radarLabels=true;
static uint32_t radarPrepared=0;
static int radarOrder[MAX_CONTACTS],radarCount=0;
static uint32_t radarFrameAt=0;
struct Dot {int x,y,index;dragon::DeviceKey key;int labelSlot=-1;};
static Dot dots[MAX_CONTACTS];static int dotCount=0;
static lv_color_t color(uint32_t c){return lv_color_hex(c);}
static lv_img_dsc_t liteBackdrop;
// Repaint instrument geometry only at startup or theme changes. Keep the internal display tile free
// for moving content; this cache costs 115 KB of the otherwise idle PSRAM.
static void prepareLiteBackdrop(lv_obj_t* root){
#if defined(BOARD_M5DIAL)||defined(BOARD_WAVESHARE_147C6)
  return; // Draw geometry directly; no 115KB backdrop on a board without PSRAM.
#endif
  static auto* pixels=(lv_color_t*)heap_caps_malloc(SCREEN_RES*SCREEN_RES*sizeof(lv_color_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  if(!pixels){Serial.println("LITE_BACKGROUND cache unavailable");return;}
  const auto& theme=radarPalette(radarTheme);
  auto* canvas=lv_canvas_create(root);lv_canvas_set_buffer(canvas,pixels,SCREEN_RES,SCREEN_RES,LV_IMG_CF_TRUE_COLOR);lv_canvas_fill_bg(canvas,color(theme.bottom),LV_OPA_COVER);
  lv_draw_rect_dsc_t field;lv_draw_rect_dsc_init(&field);field.radius=LV_RADIUS_CIRCLE;field.bg_color=color(theme.top);field.bg_grad.dir=LV_GRAD_DIR_VER;field.bg_grad.stops[0].color=field.bg_color;field.bg_grad.stops[1].color=color(theme.bottom);
  lv_canvas_draw_rect(canvas,32,32,176,176,&field);
  lv_draw_arc_dsc_t arc;lv_draw_arc_dsc_init(&arc);arc.width=1;arc.color=color(theme.grid);
  for(int r:{28,56,84})lv_canvas_draw_arc(canvas,CENTER,CENTER,r,0,359,&arc);
  arc.color=color(theme.ring);lv_canvas_draw_arc(canvas,CENTER,CENTER,117,0,359,&arc);
  arc.color=color(theme.ring);for(int a=12;a<360;a+=90)lv_canvas_draw_arc(canvas,CENTER,CENTER,92,a,a+56,&arc);
  lv_draw_line_dsc_t d;lv_draw_line_dsc_init(&d);d.width=1;d.color=color(theme.grid);
  lv_point_t horizontal[]={{24,120},{216,120}},vertical[]={{120,64},{120,180}};
  lv_canvas_draw_line(canvas,horizontal,2,&d);lv_canvas_draw_line(canvas,vertical,2,&d);
  for(int deg=0;deg<360;deg+=5){float a=deg*.0174532925f;int inner=deg%30==0?108:113;d.color=color(deg%30==0?theme.ring:theme.grid);
    lv_point_t p[]={{lv_coord_t(CENTER+lroundf(cosf(a)*inner)),lv_coord_t(CENTER+lroundf(sinf(a)*inner))},{lv_coord_t(CENTER+lroundf(cosf(a)*116)),lv_coord_t(CENTER+lroundf(sinf(a)*116))}};lv_canvas_draw_line(canvas,p,2,&d);
  }
  // Native marks avoid adding full watch assets or animated scene renderers.
  if(radarTheme==13){
    for(int side:{-1,1}){lv_point_t eye[]={{lv_coord_t(CENTER+side*8),29},{lv_coord_t(CENTER+side*31),18}};
      d.color=color(0x5a2680);d.width=9;lv_canvas_draw_line(canvas,eye,2,&d);
      d.color=color(0xcb83ff);d.width=5;lv_canvas_draw_line(canvas,eye,2,&d);
      d.color=color(0xf3dfff);d.width=2;lv_canvas_draw_line(canvas,eye,2,&d);}
  }else if(radarTheme==24){
    lv_draw_label_dsc_t label;lv_draw_label_dsc_init(&label);label.color=color(theme.sweep);label.font=&lv_font_montserrat_10;label.align=LV_TEXT_ALIGN_CENTER;
    lv_canvas_draw_text(canvas,85,7,70,&label," .--. \n(o..o)\n/||||\\");
  }
  liteBackdrop=*lv_canvas_get_img(canvas);lv_obj_del(canvas);lv_img_cache_invalidate_src(&liteBackdrop);
}
#include "radar_renderer.inc"
static lv_obj_t *root,*radar,*status,*activity,*pageLabel,*notice,*logo;
static uint8_t activityKind=1; // activity colour: 1 warning accent, 2 near count in the theme text colour
static lv_obj_t* liteStartup=nullptr;
static uint32_t liteStartupAt=0;
#include "startup_logo.inc"
static void startLiteSplash(){
  if(liteStartup)lv_obj_del(liteStartup);
  liteStartup=lv_obj_create(root);lv_obj_remove_style_all(liteStartup);
  lv_obj_set_size(liteStartup,SCREEN_RES,SCREEN_RES);lv_obj_clear_flag(liteStartup,LV_OBJ_FLAG_SCROLLABLE);
  showStartupLogo(liteStartup);liteStartupAt=millis();
}
static uint32_t noticeAt=0,lastFrame=0,frames=0;
#ifdef BOARD_M5DIAL
static constexpr uint32_t liteFrameInterval=125;
#else
static constexpr uint32_t liteFrameInterval=83;
#endif
static lv_obj_t* text(const char* value,int y,int width,const lv_font_t* font,uint32_t rgb){
  auto* o=lv_label_create(root);lv_label_set_text(o,value);lv_obj_set_size(o,width,LV_SIZE_CONTENT);lv_obj_set_pos(o,(SCREEN_RES-width)/2,y);
  lv_obj_set_style_text_font(o,font,0);lv_obj_set_style_text_color(o,color(rgb),0);lv_obj_set_style_text_align(o,LV_TEXT_ALIGN_CENTER,0);
  lv_label_set_long_mode(o,LV_LABEL_LONG_DOT);return o;
}
#include "lite_node.inc"
#ifdef BOARD_M5DIAL
#include "lite_button.h"
static void dialButton(dragon::LitePress);
static void dialSignalUpdate();
static void refreshLiteTheme();
static void dialPageChanged();
#endif
#include "lite_pages.inc"
#if defined(BOARD_WAVESHARE_147B)||defined(BOARD_WAVESHARE_147C6)
// Rows 240..319 of the 240x320 screen: a native strip under the Lite radar square.
// Everything sits in columns 34..205, the part the 172 px glass shows.
static lv_obj_t *stripTime,*stripCounts,*stripLog;
static void createInfoStrip(){
  const auto& p=radarPalette(radarTheme);
  stripTime=text("--:--",246,172,&lv_font_montserrat_22,p.text);
  stripCounts=text("",278,172,&lv_font_montserrat_14,themeUiColors(radarTheme).accent);
  stripLog=text("",298,172,&lv_font_montserrat_10,p.text);
}
static void updateInfoStrip(uint32_t now){
  static uint32_t at=0;static unsigned shownTheme=~0u,shownPage=~0u;
  if(at&&uint32_t(now-at)<1000&&shownTheme==radarTheme&&shownPage==unsigned(litePage))return;at=now;shownTheme=radarTheme;shownPage=unsigned(litePage);
  const auto& p=radarPalette(radarTheme);char v[40];
  lv_obj_set_style_text_color(stripTime,color(p.text),0);lv_obj_set_style_text_color(stripLog,color(p.text),0);lv_obj_set_style_text_color(stripCounts,color(themeUiColors(radarTheme).accent),0);
  dragon::Calendar d;clockLocal(d);
  if(wallTime())snprintf(v,sizeof(v),"%02d:%02d",d.hour,d.minute);else strlcpy(v,"--:--",sizeof(v));
  lv_label_set_text(stripTime,v);
  // The Clock page already shows the time in its own design: drop it here and move the rest up.
  const bool clockPage=litePage==LitePage::Clock;
  if(clockPage)lv_obj_add_flag(stripTime,LV_OBJ_FLAG_HIDDEN);else lv_obj_clear_flag(stripTime,LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_y(stripCounts,clockPage?262:278);lv_obj_set_y(stripLog,clockPage?288:298);
  unsigned ble=0,wifi=0;for(auto& c:contacts)if(c.used&&uint32_t(now-c.seen)<30000){if(c.ble)++ble;else ++wifi;}
  snprintf(v,sizeof(v),"BLE %u   WIFI %u",ble,wifi);lv_label_set_text(stripCounts,v);
  lv_label_set_text(stripLog,sdReady?(loggingEnabled?"SD LOG ON":"SD LOG OFF"):"NO SD CARD");
}
#endif
#ifdef BOARD_M5DIAL
#include "dial_ui.inc"
#endif
void uiBegin(){
#ifdef BOARD_WAVESHARE_147C6
  #define UI_CHK(tag) do{Serial.printf("UICHK %s %s\n",tag,heap_caps_check_integrity_all(true)?"ok":"CORRUPT");Serial.flush();}while(0)
#else
  #define UI_CHK(tag) do{}while(0)
#endif
  UI_CHK("enter");
  #if !defined(BOARD_M5DIAL)&&!defined(BOARD_WAVESHARE_147C6)
  if(!prepareThemeLogos())Serial.println("THEME_LOGOS PSRAM allocation failed / fallback logos");
  #endif
  UI_CHK("logos");
  prefsReady=litePrefs.begin("lite-ui",false);
  UI_CHK("prefs");
  if(prefsReady){unsigned saved=litePrefs.getUChar("theme",1);radarTheme=savedRadarTheme(saved);if(radarTheme!=saved)litePrefs.putUChar("theme",radarTheme);}
  candidatesOnly=true;radarRecent=true;scr_lvgl_init();
  UI_CHK("lvgl");
#if defined(BOARD_M5DIAL)||defined(BOARD_WAVESHARE_147C6)
  prepareThemeLogos(); // decoder registers with LVGL, so it must follow lv_init
#endif
  root=lv_scr_act();lv_obj_clear_flag(root,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_style_bg_color(root,color(radarPalette(radarTheme).bottom),0);
  prepareLiteBackdrop(root);
  radar=lv_obj_create(root);lv_obj_remove_style_all(radar);lv_obj_set_pos(radar,0,0);lv_obj_set_size(radar,SCREEN_RES,SCREEN_RES);lv_obj_clear_flag(radar,LV_OBJ_FLAG_SCROLLABLE);lv_obj_clear_flag(radar,LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(radar,radarDraw,LV_EVENT_DRAW_MAIN,nullptr);
  logo=lv_img_create(root);if(radarLogo(radarTheme))lv_img_set_src(logo,radarLogo(radarTheme));else lv_obj_add_flag(logo,LV_OBJ_FLAG_HIDDEN);lv_obj_align(logo,LV_ALIGN_TOP_MID,0,9);
  status=text("STARTING RADIO",44,184,&lv_font_montserrat_10,radarPalette(radarTheme).text);
  activity=text("",57,172,&lv_font_montserrat_10,themeUiColors(radarTheme).accent);
  pageLabel=text("",193,150,&lv_font_montserrat_10,radarPalette(radarTheme).text);
  notice=text("",207,132,&lv_font_montserrat_10,themeUiColors(radarTheme).ink);
  lv_obj_set_height(notice,13);lv_obj_add_flag(activity,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(notice,LV_OBJ_FLAG_HIDDEN);
  createLitePages();
#if defined(BOARD_WAVESHARE_147B)||defined(BOARD_WAVESHARE_147C6)
  createInfoStrip();
#endif
#ifdef BOARD_M5DIAL
  dialUiBegin();
#endif
  startLiteSplash();
}
void uiLoop(){
  const uint32_t now=millis();
  if(liteStartup&&uint32_t(now-liteStartupAt)>=2200){lv_obj_del(liteStartup);liteStartup=nullptr;}
  if(themeDirty&&uint32_t(now-themeChangedAt)>=1000){
    if(prefsReady&&litePrefs.putUChar("theme",radarTheme)!=1)Serial.println("LITE_THEME save failed");
    themeDirty=false;
  }
  // A running node owns the panel: no page, menu or radar frame is drawn under it.
  if(liteNodeLoop()){++radarPass;lv_timer_handler();return;}
  // Leave time between full radar draws to drain reception queues.
#ifdef BOARD_M5DIAL
  if(dialMenuVisible()){dialBadUsbTick();++radarPass;lv_timer_handler();return;}
#endif
  if(uint32_t(now-lastFrame)>=liteFrameInterval){lastFrame=radarFrameAt=now;++frames;
    if(litePage==LitePage::Radar){lv_obj_invalidate(radar);
    char value[80];snprintf(value,sizeof(value),"%s RX   %02d SIGNALS   100%%",blePhase?"BLE":"WI-FI",radarCount);lv_label_set_text(status,value);
    const bool deauth=trafficStatus.disconnectActive(now),spam=trafficStatus.bleActive(now);
    // Warnings own the line; otherwise the quiet near count, compact when the long form is too wide.
    char near[48]="";
    if(!deauth&&!spam&&dragon::nearbyText(near,sizeof(near),nearby,now)&&lv_txt_get_width(near,strlen(near),lv_obj_get_style_text_font(activity,0),lv_obj_get_style_text_letter_space(activity,0),LV_TEXT_FLAG_NONE)>lv_obj_get_content_width(activity))dragon::nearbyText(near,sizeof(near),nearby,now,true);
    const uint8_t kind=*near?2:1;if(kind!=activityKind){activityKind=kind;lv_obj_set_style_text_color(activity,color(*near?radarPalette(radarTheme).text:themeUiColors(radarTheme).accent),0);}
    lv_label_set_text(activity,deauth&&spam?"DEAUTH + BLE BURST":deauth?"DEAUTH ACTIVITY":spam?"BLE SPAM CANDIDATE":near);
    if(deauth||spam||*near)lv_obj_clear_flag(activity,LV_OBJ_FLAG_HIDDEN);else lv_obj_add_flag(activity,LV_OBJ_FLAG_HIDDEN);
    snprintf(value,sizeof(value),"%s",themeChangedAt&&uint32_t(now-themeChangedAt)<4000?radarThemeNames[radarTheme]:radarCount?"RSSI  /  STRONGER INWARD":"SCANNING  /  BLE + WI-FI");
    lv_label_set_text(pageLabel,value);
    }
    updateLitePage();
#if defined(BOARD_WAVESHARE_147B)||defined(BOARD_WAVESHARE_147C6)
    updateInfoStrip(now);
#endif
#ifdef BOARD_M5DIAL
    dialUiUpdate();
#endif
    if(!noticeAt||uint32_t(now-noticeAt)>5000)lv_obj_add_flag(notice,LV_OBJ_FLAG_HIDDEN);
  }
  ++radarPass;lv_timer_handler();
}
void uiNotify(const char* title,const char*,const dragon::DeviceKey*,bool){
  if(nodeBusy()||liteNodeHost)return;
#ifdef BOARD_M5DIAL
  if(dialMenuVisible())return;
#endif
  if(!notice||litePage!=LitePage::Radar)return;noticeAt=millis();lv_label_set_text(notice,title);lv_obj_clear_flag(notice,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(pageHint,LV_OBJ_FLAG_HIDDEN);
}
void uiShow(const String& name){
  // A running node keeps its screen: no page, menu, prompt or splash replaces it.
  if(nodeBusy()){liteNodeOpen();return;}
  liteNodeClose();
  if(name=="node"||name=="modes"){liteModesShow();return;}
#ifdef BOARD_M5DIAL
  if(name=="badusb"&&badusbSupported()){dialMenuOpen(DialMenu::BadUsb);return;}
  if(name=="menu"||name=="tools"||name=="settings"){dialMenuOpen(name=="menu"?DialMenu::Main:name=="tools"?DialMenu::Tools:DialMenu::Settings);return;}
  if(dialMenuVisible())dialMenuClose();
#endif
  if(name=="startup"){startLiteSplash();return;}for(unsigned i=0;i<LitePageCount;++i)if(name==litePageNames[i]){setLitePage(LitePage(i));return;}}
// Tools > Modes: the Dial's Modes menu, or the Lite's MODES page, on the last node used.
static void liteModesShow(){
#ifdef BOARD_M5DIAL
  if(dialMenuVisible())dialMenuClose();     // restores an unsaved brightness preview
  dialMenuOpen(DialMenu::Modes);if(liteNodeKind==NodeKind::Jcmk){dialChoice=1;dialMenuRefresh();}
#else
  liteModeChoice=liteNodeKind==NodeKind::Jcmk;liteModeFailedAt=0;setLitePage(LitePage::Modes);
#endif
}
static void refreshLiteTheme(){
  radarTheme=savedRadarTheme(radarTheme);
  themeDirty=true;themeChangedAt=millis();
  prepareLiteBackdrop(root);lv_obj_set_style_bg_color(root,color(radarPalette(radarTheme).bottom),0);
  lv_obj_set_style_text_color(status,color(radarPalette(radarTheme).text),0);
  lv_obj_set_style_text_color(pageLabel,color(radarPalette(radarTheme).text),0);
  lv_obj_set_style_text_color(activity,color(themeUiColors(radarTheme).accent),0);activityKind=1;
  lv_obj_set_style_text_color(notice,color(themeUiColors(radarTheme).ink),0);
  if(radarLogo(radarTheme)){lv_img_set_src(logo,radarLogo(radarTheme));lv_obj_clear_flag(logo,LV_OBJ_FLAG_HIDDEN);}
  else lv_obj_add_flag(logo,LV_OBJ_FLAG_HIDDEN);
  lv_obj_align(logo,LV_ALIGN_TOP_MID,0,9);setLitePage(litePage);lv_obj_invalidate(root);
  Serial.printf("LITE_THEME theme=%u name=%s\n",radarTheme,radarThemeCommands[radarTheme]);
}
void uiKey(bool held){if(held||!root)return;do{radarTheme=(radarTheme+1)%RadarThemeCount;}while(!radarThemeAllowed(radarTheme));refreshLiteTheme();}
void uiPersonalThemeChanged(){radarTheme=dragon::PersonalThemeId;refreshLiteTheme();if(prefsReady)litePrefs.putUChar("theme",radarTheme);themeDirty=false;setLitePage(LitePage::Clock);}
void uiPersonalThemeRemoved(){if(radarTheme==dragon::PersonalThemeId)radarTheme=1;refreshLiteTheme();if(prefsReady)litePrefs.putUChar("theme",radarTheme);themeDirty=false;setLitePage(LitePage::Radar);}
bool uiStopwatchKey(bool,uint64_t){return false;}
bool uiCommand(const String& c){
#ifdef BOARD_M5DIAL
  if(dialUiCommand(c))return true;
#endif
  if(c=="ui status"){Serial.printf("UI_STATUS page=%s lite=1 frames=%lu backdrop=%u frame_ms=%lu\n",liteNodeHost?"node":litePageNames[unsigned(litePage)],frames,liteBackdrop.data?1:0,static_cast<unsigned long>(liteFrameInterval));return true;}
  if(c=="radar status"){Serial.printf("RADAR_SETTINGS theme=%u labels=1 recent=1 pages=1 plotted=%u primary=%d\n",radarTheme,dotCount,radarPrimary);return true;}
  if(c=="display status"){Serial.println("DISPLAY_SETTINGS brightness=100 output=100 dim=0 off=0 dim_level=0 wake=0");return true;}
  return false;
}
