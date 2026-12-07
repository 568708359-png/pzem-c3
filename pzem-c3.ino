/*
 * ============================================================
 *  ESP32-C3 + PZEM-004T v3.0  电量计
 *  本地存储 + 内置网页 + Home Assistant
 * ------------------------------------------------------------
 *  HA 接入默认走 REST 主动推送（不需要 MQTT）：
 *    设备每秒 POST 一次 → http://HA:8123/api/states/sensor.pzem_c3
 *    HA 前端通过 WebSocket 收到变更，真正实时，无轮询延迟。
 *
 *  库依赖（Arduino 库管理器）：
 *    - ArduinoJson  by Benoit Blanchon (v7.x)
 *    - PubSubClient by Nick O'Leary   （仅 HA_MODE=1 时需要）
 *
 *  开发板：ESP32C3 Dev Module
 *  分区表：Default 4MB with spiffs
 *  USB CDC On Boot: Enabled
 * ============================================================
 */

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <ArduinoOTA.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>

#include "config.h"
#include "pzem.h"
#include "webui.h"

#if HA_MODE == 1
#include <PubSubClient.h>
#endif

// ================== 全局对象 ==================
Pzem004T  pzem;
PzemData  pz;
WebServer web(80);
Preferences prefs;

#if HA_MODE == 1
WiFiClient   net;
PubSubClient mqtt(net);
bool         mqttDiscDone = false;
#endif

#if HA_MODE == 0
WiFiClient   haClient;
uint32_t     lastPushMs = 0;
#endif

uint32_t pushOk = 0, pushErr = 0;

// ================== 运行时网络配置（网页可改，存 NVS） ==================
String   cfgSsid, cfgPass, cfgHaHost, cfgHaToken;
uint16_t cfgHaPort   = HA_PORT;
bool     apMode      = false;      // true = 正在发配网热点
bool     apFallback  = false;      // true = 连不上时开的备用热点（AP+STA 并存）
uint32_t staStartMs  = 0;          // STA 开始连接的时刻（0 = 未在尝试）

#define AP_FALLBACK_MS 90000       // 连过之后掉线多久才开备用热点（1.5 分钟）

// ================== 存储记录结构 ==================
#pragma pack(push, 1)
struct Hdr   { uint32_t magic; uint32_t head; uint32_t count; uint32_t pad[5]; };
struct Rec1m { uint32_t ts; uint16_t volt; uint16_t curr; uint16_t power; uint16_t pf; uint16_t freq; uint32_t wh; };
struct Rec1h { uint32_t ts; uint32_t wh; uint16_t avg; uint16_t mx; uint16_t volt; uint16_t n; };
struct Rec1d { uint32_t ts; uint32_t wh; uint16_t mx; uint16_t vmin; uint16_t vmax; uint16_t r; };
#pragma pack(pop)

static const char* F_1M = "/h1m.bin";
static const char* F_1H = "/h1h.bin";
static const char* F_1D = "/h1d.bin";
static const uint32_t M_1M = 0x4D315A50;
static const uint32_t M_1H = 0x48315A50;
static const uint32_t M_1D = 0x44315A50;

// ================== 运行状态 ==================
float    tierExtra    = TIER_EXTRA_KWH;   // 一户多人口额外基数
uint32_t curWh        = 0;
uint32_t dayKey       = 0;                // 当天 00:00 的时间戳
uint32_t dayStartWh   = 0;
uint32_t monthKey     = 0;                // 年*12+月
uint32_t monthStartWh = 0;
uint32_t hourKey      = 0;
uint32_t hourStartWh  = 0;
// 累计运行秒数：按增量累加，不受 millis() 49.7 天回绕影响（见 loop）
uint32_t upSec        = 0;
uint32_t upMarkMs     = 0;
bool     bucketsReady = false;

uint32_t accN = 0;
double   accV = 0, accA = 0, accP = 0, accPf = 0, accF = 0;

uint32_t hAccN = 0;
double   hAccV = 0, hAccP = 0;
uint16_t hMaxP = 0;

uint16_t dMaxP = 0, dMinV = 0, dMaxV = 0;

static const uint8_t PEND_MAX = 64;
Rec1m    pend[PEND_MAX];
uint8_t  pendN = 0;
uint32_t lastFlushMs = 0;

uint32_t lastSampleMs = 0;
uint32_t lastMinTs    = 0;

// ================== 小工具 ==================
static inline float r1(float x) { return roundf(x * 10.0f) / 10.0f; }
static inline float r2(float x) { return roundf(x * 100.0f) / 100.0f; }
static inline uint16_t sat16(double v, double mul, double cap) {
  double x = v * mul;
  if (x < 0) x = 0;
  if (x > cap) x = cap;
  return (uint16_t)lround(x);
}

// ================== 环形文件 ==================
bool ensureFile(const char* path, uint32_t magic) {
  if (!LittleFS.exists(path)) {
    File f = LittleFS.open(path, "w");
    if (!f) return false;
    Hdr h; memset(&h, 0, sizeof(h));
    h.magic = magic;
    f.write((uint8_t*)&h, sizeof(h));
    f.close();
    return true;
  }
  File f = LittleFS.open(path, "r+");
  if (!f) return false;
  Hdr h; memset(&h, 0, sizeof(h));
  f.read((uint8_t*)&h, sizeof(h));
  if (h.magic != magic) {
    memset(&h, 0, sizeof(h));
    h.magic = magic;
    f.seek(0);
    f.write((uint8_t*)&h, sizeof(h));
  }
  f.close();
  return true;
}

bool appendRec(const char* path, size_t recSize, uint32_t cap, const void* rec) {
  File f = LittleFS.open(path, "r+");
  if (!f) return false;
  Hdr h;
  if (f.read((uint8_t*)&h, sizeof(h)) != sizeof(h)) { f.close(); return false; }
  if (h.head >= cap) h.head = 0;
  f.seek(sizeof(Hdr) + (size_t)h.head * recSize);
  f.write((const uint8_t*)rec, recSize);
  h.head = (h.head + 1) % cap;
  if (h.count < cap) h.count++;
  f.seek(0);
  f.write((uint8_t*)&h, sizeof(h));
  f.close();
  return true;
}

void flushPending() {
  for (uint8_t i = 0; i < pendN; i++) appendRec(F_1M, sizeof(Rec1m), CAP_1M, &pend[i]);
  pendN = 0;
  lastFlushMs = millis();
  saveHourState();
}

// 把当前小时的累计状态落到 NVS。跟 flushPending 一起走（每 5 分钟或攒满 64 条），
// 既保证重启后当前小时的统计能接着算，又不至于把 flash 写穿。
void saveHourState() {
  prefs.putUInt("hourKey", hourKey);
  prefs.putUInt("hourWh", hourStartWh);
  prefs.putUInt("hN", hAccN);
  prefs.putFloat("hV", (float)hAccV);
  prefs.putFloat("hP", (float)hAccP);
  prefs.putUShort("hMx", hMaxP);
  prefs.end();                    // 立即 commit，掉电也不丢
  prefs.begin("pzem", false);
}

// ================== 分钟 / 小时 / 天 结算 ==================
void onMinute(uint32_t minuteTs) {
  if (!accN || !pz.valid) return;

  Rec1m r;
  r.ts    = minuteTs;
  r.volt  = sat16(accV / accN, 10.0, 6553.0);
  r.curr  = sat16(accA / accN, 100.0, 655.35);   // 0.01A 分辨率，最大 655A
  r.power = sat16(accP / accN, 1.0, 65535.0);
  double pfAvg = accPf / accN;
  if (pfAvg < 0) pfAvg = 0;
  if (pfAvg > 1) pfAvg = 1;
  r.pf    = (uint16_t)lround(pfAvg * 1000.0);
  r.freq  = sat16(accF / accN, 10.0, 6553.0);
  r.wh    = curWh;

  if (pendN < PEND_MAX) pend[pendN++] = r;

  accN = 0; accV = accA = accP = accPf = accF = 0;

  if (pendN >= PEND_MAX || millis() - lastFlushMs > (uint32_t)FLUSH_MIN * 60000UL) {
    flushPending();
  }
}

void rollHour() {
  if (!hAccN) { hMaxP = 0; hAccV = hAccP = 0; return; }
  Rec1h h;
  h.ts   = hourKey * 3600UL;
  h.wh   = curWh - hourStartWh;
  h.avg  = sat16(hAccP / hAccN, 1.0, 65535.0);
  h.mx   = hMaxP;
  h.volt = sat16(hAccV / hAccN, 10.0, 6553.0);
  h.n    = hAccN > 65535 ? 65535 : (uint16_t)hAccN;
  appendRec(F_1H, sizeof(Rec1h), CAP_1H, &h);
  hAccN = 0; hAccV = hAccP = 0; hMaxP = 0;
}

void rollDay() {
  Rec1d d;
  d.ts   = dayKey * 86400UL - (uint32_t)TZ_OFFSET_SEC;   // 该「本地日」00:00 对应的 epoch
  d.wh   = curWh > dayStartWh ? (curWh - dayStartWh) : 0;
  d.mx   = dMaxP;
  d.vmin = dMinV;
  d.vmax = dMaxV;
  d.r    = 0;
  appendRec(F_1D, sizeof(Rec1d), CAP_1D, &d);

  dMaxP = 0; dMinV = 0; dMaxV = 0;
  dayStartWh = curWh;
  prefs.putUInt("dayKey", dayKey);
  prefs.putUInt("dayWh", dayStartWh);
}

void tickBuckets(uint32_t now) {
  // 日桶按本地区时切分。原先用 now/86400（UTC 天数），会在 UTC 0 点即北京 08:00
  // 才换日，导致「今日用电」统计窗口整体偏移 8 小时（v1.2.3 修复）。
  // 小时桶仍用 UTC：偏移正好是 8 整小时，UTC 整点 == 本地整点，二者等价。
  uint32_t dk = (uint32_t)((uint64_t)(now + (uint32_t)TZ_OFFSET_SEC) / 86400ULL);
  uint32_t hk = now / 3600UL;
  time_t tt = now;
  struct tm tmv;
  localtime_r(&tt, &tmv);
  uint32_t mk = (uint32_t)((tmv.tm_year + 1900) * 12 + tmv.tm_mon);

  if (!bucketsReady) {
    bucketsReady = true;
    // 同一小时内重启：沿用 NVS 里的起点与累加器，当前小时的 wh / 均值 / 峰值都不归零
    if (hourKey != hk || hourStartWh > curWh) {
      hourKey = hk; hourStartWh = curWh;
      hAccN = 0; hAccV = hAccP = 0; hMaxP = 0;
    }
    if (monthKey != mk || monthStartWh > curWh) {
      monthKey = mk; monthStartWh = curWh;
      prefs.putUInt("monKey", monthKey);
      prefs.putUInt("monWh", monthStartWh);
    }
    if (dayKey != dk || dayStartWh > curWh) {
      // 跨日之后才启动：NVS 里还留着昨日 00:00 的读数，把这段用量补记成一条日记录。
      // 否则「0 点到重启」之间（PZEM 一直带电在计量）的用电会被新起点直接吞掉。
      if (dayKey >= 20000UL && dayKey != dk && dayStartWh > 0 && curWh > dayStartWh) {
        Rec1d d;
        d.ts   = dayKey * 86400UL - (uint32_t)TZ_OFFSET_SEC;
        d.wh   = curWh - dayStartWh;
        d.mx   = dMaxP;      // 重启后这些极值为 0，只有 wh 有意义
        d.vmin = dMinV;
        d.vmax = dMaxV;
        d.r    = 0;
        appendRec(F_1D, sizeof(Rec1d), CAP_1D, &d);
        Serial.println(F("[PZEM] 补记跨日重启前的日用量"));
      }
      dayKey = dk; dayStartWh = curWh;
      prefs.putUInt("dayKey", dayKey);
      prefs.putUInt("dayWh", dayStartWh);
    }
    saveHourState();      // 首启就把小时起点落盘，避免启动后 5 分钟内再重启又丢一次
    return;
  }

  if (hk != hourKey) {
    rollHour();          // 内部已把 hAccN / hAccV / hAccP / hMaxP 复位
    hourKey = hk;
    hourStartWh = curWh;
    saveHourState();     // 跨小时立即落盘，别等 5 分钟 flush —— 否则这期间重启会丢起点
  }
  if (dk != dayKey) {
    rollDay();
    dayKey = dk;
  }
  if (mk != monthKey) {          // 每月 1 日 0 点重置阶梯档位
    monthKey = mk;
    monthStartWh = curWh;
    prefs.putUInt("monKey", monthKey);
    prefs.putUInt("monWh", monthStartWh);
    Serial.println(F("[PZEM] 进入新月份，阶梯档位归零"));
  }
}

// ================== 采样 ==================
void sampleOnce() {
  if (!pzem.read(pz)) return;

  curWh = (uint32_t)lround(pz.energy * 1000.0);

  accV += pz.voltage; accA += pz.current; accP += pz.power;
  accPf += pz.pf;     accF += pz.frequency; accN++;

  hAccV += pz.voltage; hAccP += pz.power; hAccN++;
  if (pz.power > hMaxP) hMaxP = (uint16_t)min(pz.power, 65535.0f);

  if (pz.power > dMaxP) dMaxP = (uint16_t)min(pz.power, 65535.0f);
  uint16_t v10 = (uint16_t)min(pz.voltage * 10.0f, 65535.0f);
  if (v10 > dMaxV) dMaxV = v10;
  if (dMinV == 0 || v10 < dMinV) dMinV = v10;
}

float todayKwh() {
  if (curWh < dayStartWh) return 0;
  return (curWh - dayStartWh) / 1000.0f;
}

// ================== 阶梯电价 ==================
bool isSummer() {
  time_t n = time(nullptr);
  if (n < 1700000000UL) return true;
  struct tm t;
  localtime_r(&n, &t);
  int m = t.tm_mon + 1;
  return (m >= 5 && m <= 10);
}

float tier1Lim() { return (isSummer() ? TIER1_SUMMER : TIER1_WINTER) + tierExtra; }
float tier2Lim() { return (isSummer() ? TIER2_SUMMER : TIER2_WINTER) + tierExtra; }

float monthKwh() {
  if (curWh <= monthStartWh) return 0;
  return (curWh - monthStartWh) / 1000.0f;
}

uint8_t tierOf(float kwh) {
  if (kwh <= tier1Lim()) return 1;
  if (kwh <= tier2Lim()) return 2;
  return 3;
}

float marginalRate() {
  uint8_t t = tierOf(monthKwh());
  return PRICE_T1 + (t == 1 ? 0.0f : (t == 2 ? PRICE_T2_ADD : PRICE_T3_ADD));
}

// 阶梯电价是「分段累加」：把本月电量切成三段分别乘单价
float costOf(float kwh) {
  if (kwh <= 0) return 0;
  float a = tier1Lim(), b = tier2Lim();
  float r1 = PRICE_T1, r2 = PRICE_T1 + PRICE_T2_ADD, r3 = PRICE_T1 + PRICE_T3_ADD;
  if (kwh <= a) return kwh * r1;
  if (kwh <= b) return a * r1 + (kwh - a) * r2;
  return a * r1 + (b - a) * r2 + (kwh - b) * r3;
}

// 今日电费 = 当月累计电费的增量（跨档时自动按新档位计价）
float todayCost() {
  float startKwh = (dayStartWh > monthStartWh) ? (dayStartWh - monthStartWh) / 1000.0f : 0.0f;
  float c = costOf(monthKwh()) - costOf(startKwh);
  return c > 0 ? c : 0;
}

// ================== 历史查询 ==================
#define MAXB 720
static float    bv[MAXB];
static uint16_t bn[MAXB];

void handleHistory() {
  String r = web.arg("r");

  uint32_t span = 86400, step = 120;
  int src = 0;
  if      (r == "1h")  { span = 3600;     step = 60;     src = 0; }
  else if (r == "6h")  { span = 21600;    step = 60;     src = 0; }
  else if (r == "24h") { span = 86400;    step = 120;    src = 0; }
  // CAP_1M 名义 2880 条 = 48h，但「当前这一分钟」还没落盘，实际只覆盖 47h59m。
  // 取 47.5h 留出余量，否则最早那一格永远是空的。
  else if (r == "48h") { span = 171000;   step = 300;    src = 0; }
  else if (r == "7d")  { span = 604800;   step = 3600;   src = 1; }
  else if (r == "30d") { span = 2592000;  step = 10800;  src = 1; }
  else if (r == "60d") { span = 5184000;  step = 21600;  src = 1; }
  else if (r == "1y")  { span = 31536000; step = 86400;  src = 2; }

  uint32_t now = (uint32_t)time(nullptr);
  uint32_t t0 = now > span ? now - span : 0;
  // 日桶的 ts 按本地零点写入（见 rollDay），对齐基准也必须跟本地时区走。
  // 若这里仍按 UTC 取整，ts-t0 就不再是 step 的整数倍：
  // 每天整体错 8 小时，且相邻两天会挤进同一槽位被累加。
  // step 为 60/120/300/3600 时无需偏移（28800 能被它们整除，UTC 整点即本地整点）。
  uint32_t align = (step >= 86400) ? (uint32_t)TZ_OFFSET_SEC : 0;
  t0 -= (t0 + align) % step;
  uint32_t slots = (now - t0) / step + 1;
  if (slots > MAXB) slots = MAXB;

  memset(bv, 0, sizeof(bv));
  memset(bn, 0, sizeof(bn));

  const char* path = (src == 0) ? F_1M : (src == 1 ? F_1H : F_1D);
  size_t recSize = (src == 0) ? sizeof(Rec1m) : (src == 1 ? sizeof(Rec1h) : sizeof(Rec1d));
  uint32_t cap = (src == 0) ? CAP_1M : (src == 1 ? CAP_1H : CAP_1D);

  File f = LittleFS.open(path, "r");
  if (f) {
    Hdr h;
    if (f.read((uint8_t*)&h, sizeof(h)) == sizeof(h) && h.count > 0) {
      if (h.count > cap) h.count = cap;
      uint32_t start = (h.count >= cap) ? h.head : (h.head + cap - h.count) % cap;
      union { uint32_t u; Rec1m m; Rec1h hr; Rec1d d; uint8_t raw[24]; } b;
      for (uint32_t i = 0; i < h.count; i++) {
        uint32_t idx = (start + i) % cap;
        f.seek(sizeof(Hdr) + (size_t)idx * recSize);
        if (f.read(b.raw, recSize) != recSize) break;

        uint32_t ts, val;
        if (src == 0)      { ts = b.m.ts;  val = b.m.power; }
        else if (src == 1) { ts = b.hr.ts; val = b.hr.wh; }
        else               { ts = b.d.ts;  val = b.d.wh; }

        if (ts < t0) continue;
        uint32_t k = (ts - t0) / step;
        if (k >= slots) continue;

        bv[k] += (float)val;
        if (bn[k] < 65000) bn[k]++;
      }
    }
    f.close();
  }

  uint32_t last = 0;
  for (uint32_t i = 0; i < slots; i++) if (bn[i]) last = i;
  slots = last + 1;

  JsonDocument doc;
  doc["r"]    = r;
  doc["u"]    = (src == 0) ? "W" : "kWh";
  doc["step"] = step;
  doc["t0"]   = t0;
  JsonArray arr = doc["v"].to<JsonArray>();
  for (uint32_t i = 0; i < slots; i++) {
    float x = 0;
    if (bn[i]) x = (src == 0) ? (bv[i] / bn[i]) : (bv[i] / 1000.0f);
    arr.add(r2(x));
  }

  String s;
  serializeJson(doc, s);
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", s);
}

// ================== CSV 导出 ==================
void handleExport() {
  String r = web.arg("r");
  int src = 0;
  const char* path = F_1M;
  size_t recSize = sizeof(Rec1m);
  uint32_t cap = CAP_1M;
  if (r == "1h") { src = 1; path = F_1H; recSize = sizeof(Rec1h); cap = CAP_1H; }
  if (r == "1d") { src = 2; path = F_1D; recSize = sizeof(Rec1d); cap = CAP_1D; }

  web.setContentLength(CONTENT_LENGTH_UNKNOWN);
  web.send(200, "text/csv; charset=utf-8", "");

  if (src == 0)      web.sendContent("epoch,time,voltage_V,current_A,power_W,pf,freq_Hz,energy_Wh\r\n");
  else if (src == 1) web.sendContent("epoch,time,energy_Wh,avg_power_W,max_power_W,voltage_V\r\n");
  else               web.sendContent("epoch,time,energy_Wh,max_power_W,vmin_V,vmax_V\r\n");

  File f = LittleFS.open(path, "r");
  if (f) {
    Hdr h;
    if (f.read((uint8_t*)&h, sizeof(h)) == sizeof(h) && h.count > 0) {
      if (h.count > cap) h.count = cap;
      uint32_t start = (h.count >= cap) ? h.head : (h.head + cap - h.count) % cap;
      union { Rec1m m; Rec1h hr; Rec1d d; uint8_t raw[24]; } b;
      char line[96];
      for (uint32_t i = 0; i < h.count; i++) {
        uint32_t idx = (start + i) % cap;
        f.seek(sizeof(Hdr) + (size_t)idx * recSize);
        if (f.read(b.raw, recSize) != recSize) break;
        uint32_t ts = b.m.ts;
        struct tm tmv;
        time_t tt = ts;
        localtime_r(&tt, &tmv);
        char tb[24];
        strftime(tb, sizeof(tb), "%Y-%m-%d %H:%M", &tmv);

        if (src == 0) {
          snprintf(line, sizeof(line), "%u,%s,%.1f,%.3f,%.1f,%.3f,%.1f,%u\r\n",
                   ts, tb, b.m.volt / 10.0, b.m.curr / 100.0, (float)b.m.power,
                   b.m.pf / 1000.0, b.m.freq / 10.0, b.m.wh);
        } else if (src == 1) {
          snprintf(line, sizeof(line), "%u,%s,%u,%u,%u,%.1f\r\n",
                   ts, tb, b.hr.wh, b.hr.avg, b.hr.mx, b.hr.volt / 10.0);
        } else {
          snprintf(line, sizeof(line), "%u,%s,%u,%u,%.1f,%.1f\r\n",
                   ts, tb, b.d.wh, b.d.mx, b.d.vmin / 10.0, b.d.vmax / 10.0);
        }
        web.sendContent(line);
        delay(0);
      }
    }
    f.close();
  }
  web.sendContent("");
}

// ================== 实时数据 ==================
void handleLive() {
  JsonDocument d;
  d["v"]     = r1(pz.voltage);
  d["a"]     = r2(pz.current);
  d["p"]     = r1(pz.power);
  d["pf"]    = r2(pz.pf);
  d["f"]     = r1(pz.frequency);
  d["e"]     = r2(pz.energy);
  d["today"] = r2(todayKwh());
  d["cost"]  = r2(todayCost());
  d["mkwh"]  = r2(monthKwh());
  d["mcost"] = r2(costOf(monthKwh()));
  d["tier"]  = tierOf(monthKwh());
  d["t1"]    = r1(tier1Lim());
  d["t2"]    = r1(tier2Lim());
  d["summer"]= isSummer() ? 1 : 0;
  d["extra"] = tierExtra;
  d["rate"]  = r2(marginalRate());
  d["pmax"]  = dMaxP;
  d["ok"]    = pz.valid;
  d["alarm"] = pz.alarm;
  d["rssi"]  = WiFi.RSSI();
  d["up"]    = upSec;
  d["heap"]  = ESP.getFreeHeap();
  d["n"]     = pz.ok;
  d["err"]   = pz.err;
  d["ip"]    = (apMode ? WiFi.softAPIP() : WiFi.localIP()).toString();
  d["ap"]    = apMode ? 1 : 0;
  d["ssid"]  = apMode ? String(AP_SSID) : WiFi.SSID();
  d["fs"]    = (uint32_t)(LittleFS.usedBytes() / 1024);
  d["pok"]   = pushOk;
  d["perr"]  = pushErr;
  d["mode"]  = HA_MODE;

  String s;
  serializeJson(d, s);
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", s);
}

void handleConfigGet() {
  JsonDocument d;
  d["fw"]      = FW_VERSION;
  d["dev"]     = DEVICE_ID;
  d["addr"]    = pzem.address();
  d["cap1m"]   = CAP_1M;
  d["cap1h"]   = CAP_1H;
  d["cap1d"]   = CAP_1D;
  d["fsUsed"]  = LittleFS.usedBytes();
  d["fsTotal"] = LittleFS.totalBytes();
  d["extra"]   = tierExtra;
  d["summer"]  = isSummer() ? 1 : 0;
  d["p1"]      = PRICE_T1;
  d["p2"]      = PRICE_T1 + PRICE_T2_ADD;
  d["p3"]      = PRICE_T1 + PRICE_T3_ADD;
  d["t1"]      = tier1Lim();
  d["t2"]      = tier2Lim();
  String s;
  serializeJson(d, s);
  web.send(200, "application/json", s);
}

void handleConfigPost() {
  // 目前只有「一户多人口」这一项可调：extra=0 或 100
  if (web.hasArg("extra")) {
    float e = web.arg("extra").toFloat();
    if (e < 0) e = 0;
    if (e > 500) e = 500;
    tierExtra = e;
    prefs.putFloat("extra", tierExtra);
    web.send(200, "application/json", "{\"ok\":1}");
    return;
  }
  if (web.hasArg("plain")) {
    JsonDocument d;
    if (!deserializeJson(d, web.arg("plain")) && d["extra"].is<float>()) {
      tierExtra = d["extra"].as<float>();
      prefs.putFloat("extra", tierExtra);
      web.send(200, "application/json", "{\"ok\":1}");
      return;
    }
  }
  web.send(400, "application/json", "{\"err\":\"no field\"}");
}

// ================== 网络配置：读 NVS / 开热点 / 连路由 ==================
void loadNetCfg() {
  cfgSsid    = prefs.getString("w_ssid",  WIFI_SSID);
  cfgPass    = prefs.getString("w_pass",  WIFI_PASS);
  cfgHaHost  = prefs.getString("ha_host", HA_HOST);
  cfgHaToken = prefs.getString("ha_tok",  HA_TOKEN);
  cfgHaPort  = prefs.getUShort("ha_port", HA_PORT);
}

void startAP(bool withSta) {
  apMode = true;
  if (withSta) {
    // AP + STA 并存：热点照开，同时继续在后台试着连原来的 WiFi
    WiFi.mode(WIFI_AP_STA);
    WiFi.setHostname(WIFI_HOST);
    WiFi.setSleep(false);
    WiFi.begin(cfgSsid.c_str(), cfgPass.c_str());
    staStartMs = millis();
  } else {
    WiFi.mode(WIFI_AP);
  }
  if (strlen(AP_PASS) >= 8) WiFi.softAP(AP_SSID, AP_PASS);
  else                      WiFi.softAP(AP_SSID);
  Serial.printf("[WiFi] 配网模式  SSID=%s  密码=%s  http://%s/\n",
                AP_SSID, AP_PASS, WiFi.softAPIP().toString().c_str());
}

void startSTA() {
  apMode = false;
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(WIFI_HOST);
  WiFi.setSleep(false);
  WiFi.begin(cfgSsid.c_str(), cfgPass.c_str());
  staStartMs = millis();
  Serial.printf("[WiFi] 正在连接 \"%s\" ...\n", cfgSsid.c_str());
}

void beginNet() {
  loadNetCfg();
  ArduinoOTA.setHostname(WIFI_HOST);
  if (cfgSsid.length() == 0) { startAP(false); return; }
  startSTA();
}

// ---- GET /api/wifi ----
void handleWifiGet() {
  JsonDocument d;
  d["ap"]    = apMode ? 1 : 0;
  d["ssid"]  = apMode ? String(AP_SSID) : WiFi.SSID();
  d["saved"] = cfgSsid;
  d["ip"]    = (apMode ? WiFi.softAPIP() : WiFi.localIP()).toString();
  d["rssi"]  = apMode ? 0 : WiFi.RSSI();
  d["host"]  = WIFI_HOST;
  String s;
  serializeJson(d, s);
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", s);
}

// ---- POST /api/wifi  (ssid, pass) ----
void handleWifiPost() {
  if (!web.hasArg("ssid")) {
    web.send(400, "application/json", "{\"err\":\"no ssid\"}");
    return;
  }
  String ssid = web.arg("ssid"); ssid.trim();
  String pass = web.arg("pass");
  if (ssid.length() == 0 || ssid.length() > 32) {
    web.send(400, "application/json", "{\"err\":\"bad ssid\"}");
    return;
  }
  prefs.putString("w_ssid", ssid);
  if (pass.length() > 0) prefs.putString("w_pass", pass);   // 留空则保留原密码
  web.send(200, "application/json", "{\"ok\":1}");
  Serial.printf("[WiFi] 已保存 \"%s\"，即将重启\n", ssid.c_str());
  delay(1200);
  ESP.restart();
}

// ---- GET /api/ha ----
void handleHaGet() {
  JsonDocument d;
  d["host"]     = cfgHaHost;
  d["port"]     = cfgHaPort;
  d["entity"]   = HA_ENTITY;
  d["hasToken"] = cfgHaToken.length() > 0 ? 1 : 0;
  d["mode"]     = HA_MODE;
  d["ok"]       = pushOk;
  d["err"]      = pushErr;
  String s;
  serializeJson(d, s);
  web.sendHeader("Cache-Control", "no-store");
  web.send(200, "application/json", s);
}

// ---- POST /api/ha  (host, port, token) ----
void handleHaPost() {
  // 空值一律视为「不修改」，避免网页上留空把已存配置清掉
  if (web.hasArg("host"))  {
    String h = web.arg("host"); h.trim();
    if (h.length() > 0) cfgHaHost = h;
  }
  if (web.hasArg("token")) {
    String t = web.arg("token"); t.trim();
    if (t.length() > 0) cfgHaToken = t;
  }
  if (web.hasArg("port"))  {
    long p = web.arg("port").toInt();
    if (p > 0 && p < 65536) cfgHaPort = (uint16_t)p;
  }
  prefs.putString("ha_host", cfgHaHost);
  prefs.putString("ha_tok",  cfgHaToken);
  prefs.putUShort("ha_port", cfgHaPort);
  pushErr = 0;                        // 换了配置，重新计数
  web.send(200, "application/json", "{\"ok\":1}");
}

void handleReset() {
  flushPending();
  LittleFS.remove(F_1M);
  LittleFS.remove(F_1H);
  LittleFS.remove(F_1D);
  ensureFile(F_1M, M_1M);
  ensureFile(F_1H, M_1H);
  ensureFile(F_1D, M_1D);
  prefs.putUInt("dayKey", 0);
  prefs.putUInt("dayWh", 0);
  prefs.putUInt("monKey", 0);
  prefs.putUInt("monWh", 0);
  dayKey = 0; dayStartWh = curWh;
  monthKey = 0; monthStartWh = curWh;
  bucketsReady = false;
  dMaxP = 0; dMinV = 0; dMaxV = 0;
  hMaxP = 0; hAccN = 0; hAccV = 0; hAccP = 0;
  pz.ok = 0; pz.err = 0;
  web.send(200, "application/json", "{\"ok\":1}");
}

void handleResetPzem() {
  bool ok = pzem.resetEnergy();
  web.send(200, "application/json", ok ? "{\"ok\":1}" : "{\"err\":1}");
}

// ================== HA 推送（模式 0） ==================
#if HA_MODE == 0
void pushHA() {
  if (cfgHaHost.length() == 0 || cfgHaToken.length() < 20) return;
  uint32_t ms = millis();
  if (ms - lastPushMs < HA_PUSH_MS) return;
  lastPushMs = ms;

  char payload[560];
  int len = snprintf(payload, sizeof(payload),
    "{\"state\":\"%.1f\",\"attributes\":{"
    "\"friendly_name\":\"%s\",\"unit_of_measurement\":\"W\",\"device_class\":\"power\","
    "\"icon\":\"mdi:lightning-bolt\","
    "\"voltage\":%.1f,\"current\":%.3f,\"power\":%.1f,\"power_factor\":%.2f,"
    "\"frequency\":%.1f,\"energy_kwh\":%.2f,\"today_kwh\":%.2f,\"today_cost\":%.2f,"
    "\"month_kwh\":%.2f,\"month_cost\":%.2f,\"tier\":%u,\"rate\":%.4f,"
    "\"max_power\":%u,\"rssi\":%d,\"uptime\":%u}}",
    pz.power, DEVICE_NAME, pz.voltage, pz.current, pz.power, pz.pf,
    pz.frequency, pz.energy, todayKwh(), todayCost(),
    monthKwh(), costOf(monthKwh()), (unsigned)tierOf(monthKwh()), marginalRate(),
    (unsigned)dMaxP, WiFi.RSSI(), (unsigned)(ms / 1000));

  HTTPClient http;
  http.setReuse(true);
  // 600ms 太紧：HA 写 recorder / 重启加载时偶尔会超过，造成约 6% 的假失败。
  // 正常响应是 20ms 级，放宽只是抬高失败阈值，不影响实时性。
  http.setConnectTimeout(1500);
  http.setTimeout(2000);
  String uri = String("/api/states/") + HA_ENTITY;
  if (!http.begin(haClient, cfgHaHost.c_str(), cfgHaPort, uri)) { pushErr++; return; }
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Authorization", String("Bearer ") + cfgHaToken);

  int code = http.POST((uint8_t*)payload, len);
  if (code == 200 || code == 201) {
    pushOk++;
  } else {
    pushErr++;
    haClient.stop();          // 连接失效，重建
  }
  http.end();
}
#endif

// ================== MQTT（模式 1，可选） ==================
#if HA_MODE == 1
void discSensor(const char* key, const char* name, const char* unit,
                const char* dclass, const char* sclass, const char* tpl, const char* icon) {
  JsonDocument d;
  d["name"]    = name;
  d["uniq_id"] = String(DEVICE_ID) + "_" + key;
  d["stat_t"]  = String(MQTT_BASE) + "/state";
  d["avty_t"]  = String(MQTT_BASE) + "/avail";
  d["val_tpl"] = tpl;
  if (unit && *unit)     d["unit_of_measurement"] = unit;
  if (dclass && *dclass) d["dev_cla"] = dclass;
  if (sclass && *sclass) d["stat_cla"] = sclass;
  if (icon && *icon)     d["ic"] = icon;

  JsonObject dev = d["dev"].to<JsonObject>();
  dev["ids"].to<JsonArray>().add(DEVICE_ID);
  dev["name"] = DEVICE_NAME;
  dev["mf"]   = "DIY";
  dev["mdl"]  = "ESP32-C3 + PZEM-004T";
  dev["sw"]   = FW_VERSION;
  dev["cu"]   = String("http://") + WiFi.localIP().toString() + "/";

  String topic = String(MQTT_DISC) + "/sensor/" + DEVICE_ID + "_" + key + "/config";
  String payload;
  serializeJson(d, payload);
  mqtt.publish(topic.c_str(), payload.c_str(), true);
  delay(20);
}

void publishDiscovery() {
  discSensor("voltage", "电压", "V", "voltage", "measurement", "{{ value_json.v }}", "mdi:flash");
  discSensor("current", "电流", "A", "current", "measurement", "{{ value_json.a }}", "mdi:current-ac");
  discSensor("power",   "功率", "W", "power", "measurement", "{{ value_json.p }}", "mdi:lightning-bolt");
  discSensor("pf",      "功率因数", "", "power_factor", "measurement", "{{ value_json.pf }}", "mdi:sine-wave");
  discSensor("freq",    "电网频率", "Hz", "frequency", "measurement", "{{ value_json.f }}", "mdi:sine-wave");
  discSensor("energy",  "累计电量", "kWh", "energy", "total_increasing", "{{ value_json.e }}", "mdi:counter");
  discSensor("today",   "今日用电", "kWh", "energy", "total", "{{ value_json.today }}", "mdi:calendar-today");
  discSensor("cost",    "今日电费", "元", "monetary", "total", "{{ value_json.cost }}", "mdi:currency-cny");
  mqttDiscDone = true;
}

void mqttReconnect() {
  static uint32_t lastTry = 0;
  if (millis() - lastTry < 5000) return;
  lastTry = millis();

  String avail = String(MQTT_BASE) + "/avail";
  bool ok = strlen(MQTT_USER) > 0
              ? mqtt.connect(DEVICE_ID, MQTT_USER, MQTT_PASS, avail.c_str(), 1, true, "offline")
              : mqtt.connect(DEVICE_ID, nullptr, nullptr, avail.c_str(), 1, true, "offline");
  if (ok) {
    mqtt.publish(avail.c_str(), "online", true);
    publishDiscovery();
    Serial.println(F("[MQTT] 已连接"));
  }
}

void publishState() {
  if (!mqtt.connected()) return;
  static uint32_t last = 0;
  if (millis() - last < 1000) return;
  last = millis();
  JsonDocument d;
  d["v"]     = r1(pz.voltage);
  d["a"]     = r2(pz.current);
  d["p"]     = r1(pz.power);
  d["pf"]    = r2(pz.pf);
  d["f"]     = r1(pz.frequency);
  d["e"]     = r2(pz.energy);
  d["today"] = r2(todayKwh());
  d["cost"]  = r2(todayCost());
  d["mkwh"]  = r2(monthKwh());
  d["mcost"] = r2(costOf(monthKwh()));
  d["tier"]  = tierOf(monthKwh());
  String s;
  serializeJson(d, s);
  mqtt.publish((String(MQTT_BASE) + "/state").c_str(), s.c_str(), true);
}
#endif

// ================== WiFi / mDNS / OTA ==================
void wifiCheck() {
  static uint32_t lastCheck = 0;
  static uint32_t lastTry   = 0;
  static uint32_t downSince = 0;      // 掉线起始时刻，0 = 现在在线
  static bool     netReady  = false;
  static bool     everUp    = false;

  if (apMode && !apFallback) return;      // 纯配网热点期间不做重连
  if (millis() - lastCheck < 3000) return;
  lastCheck = millis();

  if (WiFi.status() == WL_CONNECTED) {
    downSince = 0;
    if (apFallback) {                     // 备用热点期间又连上了 → 收热点
      apFallback = false;
      apMode     = false;
      WiFi.softAPdisconnect(true);
      WiFi.mode(WIFI_STA);
      Serial.println(F("[WiFi] 已连回，关闭备用热点"));
    }
    if (!netReady) {
      netReady = true;
      everUp   = true;
      staStartMs = 0;
      Serial.printf("[WiFi] 已连接 %s\n", WiFi.localIP().toString().c_str());
      if (MDNS.begin(WIFI_HOST)) {
        MDNS.addService("http", "tcp", 80);
        Serial.printf("[mDNS] http://%s.local\n", WIFI_HOST);
      }
      ArduinoOTA.begin();
    }
    return;
  }

  if (netReady) { netReady = false; Serial.println(F("[WiFi] 断开")); }
  if (!downSince) downSince = millis();

  // 从来没连上过，且等超时了 → 转配网热点
  if (!everUp && staStartMs && millis() - staStartMs > WIFI_TIMEOUT_MS) {
    staStartMs = 0;
    Serial.println(F("[WiFi] 连不上，转配网热点"));
    startAP(false);
    return;
  }

  // 连过之后长时间掉线（改密码 / 路由不在）→ 开备用热点，同时继续后台重连
  if (everUp && !apFallback && millis() - downSince > AP_FALLBACK_MS) {
    Serial.println(F("[WiFi] 长时间连不上，开备用热点 PZEM-C3-Setup（192.168.4.1）改配置"));
    apFallback = true;
    startAP(true);
    return;
  }

  // 连过之后掉线（或还在首次尝试）→ 每 10 秒重试
  if (millis() - lastTry > 10000) {
    lastTry = millis();
    if (cfgSsid.length() == 0) { startAP(false); return; }
    WiFi.disconnect();
    WiFi.begin(cfgSsid.c_str(), cfgPass.c_str());
    if (!staStartMs) staStartMs = millis();
  }
}

// ================== setup / loop ==================
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.printf("\n=== %s  v%s  (HA_MODE=%d) ===\n", DEVICE_NAME, FW_VERSION, HA_MODE);

  if (!LittleFS.begin(true)) Serial.println(F("[FS] 挂载失败"));

  prefs.begin("pzem", false);
  tierExtra    = prefs.getFloat("extra", TIER_EXTRA_KWH);
  dayKey       = prefs.getUInt("dayKey", 0);
  dayStartWh   = prefs.getUInt("dayWh", 0);
  monthKey     = prefs.getUInt("monKey", 0);
  monthStartWh = prefs.getUInt("monWh", 0);
  // 当前小时的累计状态：同一小时内重启可以直接接着算
  hourKey      = prefs.getUInt("hourKey", 0);
  hourStartWh  = prefs.getUInt("hourWh", 0);
  hAccN        = prefs.getUInt("hN", 0);
  hAccV        = prefs.getFloat("hV", 0);
  hAccP        = prefs.getFloat("hP", 0);
  hMaxP        = prefs.getUShort("hMx", 0);

  ensureFile(F_1M, M_1M);
  ensureFile(F_1H, M_1H);
  ensureFile(F_1D, M_1D);
  Serial.printf("[FS] 已用 %u KB / %u KB\n",
                (unsigned)(LittleFS.usedBytes() / 1024), (unsigned)(LittleFS.totalBytes() / 1024));

  pzem.begin(Serial1, PZEM_RX_PIN, PZEM_TX_PIN, PZEM_ADDR);

  beginNet();                    // 读 NVS 里的 WiFi；没配过就开配网热点

  configTzTime(TZ_STR, "ntp.aliyun.com", "ntp.tencent.com", "pool.ntp.org");

#if HA_MODE == 1
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setBufferSize(1024);
  mqtt.setKeepAlive(30);
#endif

  web.on("/", HTTP_GET, []() {
    web.sendHeader("Cache-Control", "max-age=3600");
    web.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
  });
  web.on("/setup", HTTP_GET, []() {
    web.sendHeader("Cache-Control", "no-store");
    web.send_P(200, "text/html; charset=utf-8", SETUP_HTML);
  });
  web.on("/api/live",      HTTP_GET, handleLive);
  web.on("/api/history",   HTTP_GET, handleHistory);
  web.on("/api/export",    HTTP_GET, handleExport);
  web.on("/api/config",    HTTP_GET, handleConfigGet);
  web.on("/api/config",    HTTP_POST, handleConfigPost);
  web.on("/api/reset",     HTTP_POST, handleReset);
  web.on("/api/resetpzem", HTTP_POST, handleResetPzem);
  web.on("/api/wifi",      HTTP_GET,  handleWifiGet);
  web.on("/api/wifi",      HTTP_POST, handleWifiPost);
  web.on("/api/ha",        HTTP_GET,  handleHaGet);
  web.on("/api/ha",        HTTP_POST, handleHaPost);
  web.onNotFound([]() { web.send(404, "text/plain", "404"); });
  web.begin();

  lastSampleMs = millis();
  lastFlushMs  = millis();
  Serial.println(F("[Web] 启动 80 端口"));
}

void loop() {
  uint32_t ms = millis();

  // 累计 uptime：只看「本帧 - 上次累加点」的增量，uint32 减法在 millis() 回绕时仍正确
  {
    uint32_t dt = ms - upMarkMs;
    if (dt >= 1000) {
      upSec    += dt / 1000;
      upMarkMs += (dt / 1000) * 1000;
    }
  }

  if (ms - lastSampleMs >= SAMPLE_MS) {
    lastSampleMs = ms;
    sampleOnce();
  }

  uint32_t now = (uint32_t)time(nullptr);
  if (now > 1700000000UL) {
    uint32_t m = now - (now % 60);
    if (lastMinTs == 0) {
      lastMinTs = m;
    } else if (m > lastMinTs) {
      if (m - lastMinTs > 300) lastMinTs = m - 60;
      while (m > lastMinTs) {
        onMinute(lastMinTs);
        lastMinTs += 60;
      }
    }
    if (pz.valid) tickBuckets(now);
  }

#if HA_MODE == 0
  if (WiFi.status() == WL_CONNECTED) pushHA();
#endif

#if HA_MODE == 1
  if (WiFi.status() == WL_CONNECTED) {
    if (!mqtt.connected()) mqttReconnect();
    else { mqtt.loop(); publishState(); }
  }
#endif

  web.handleClient();
  ArduinoOTA.handle();
  wifiCheck();
  delay(2);
}
