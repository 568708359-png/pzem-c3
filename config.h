#pragma once

// =====================================================
//  用户配置区：只需要改这个文件
// =====================================================

#define FW_VERSION      "1.2.6"
#define DEVICE_ID       "pzem-c3"        // 唯一 ID，多台设备务必不同
#define DEVICE_NAME     "入户电量计"

// ---------------- WiFi ----------------
// 这里的值只是「出厂默认」。留空则开机直接进配网热点，
// 连上之后所有网络参数都能在设备网页上改，存在 NVS 里，不用重新烧录。
#define WIFI_SSID       ""               // 想让设备开机自己连就填这里；留空 = 配网模式
#define WIFI_PASS       ""
#define WIFI_HOST       "pzem-c3"        // 局域网访问 http://pzem-c3.local

// 配网热点：设备连不上 WiFi 时自己发出来的 AP
#define AP_SSID         "PZEM-C3-Setup"
#define AP_PASS         "pzem12345"      // 至少 8 位；改成 "" 则是开放热点
#define WIFI_TIMEOUT_MS 25000            // STA 连不上多少毫秒后转配网热点

// ---------------- 接入 HA 的三种方式 ----------------
//   0 = REST 主动推送（推荐：不需要 MQTT，1 秒一推，HA 里是真实时）
//   1 = MQTT 自动发现（需要 MQTT broker，可选）
//   2 = 只跑本地网页，由 HA 用 rest 平台自己来拉
#define HA_MODE         0

// --- 模式 0 需要的参数（默认值，同样可以在网页上改） ---
// HA「个人资料 → 安全 → 长期访问令牌」里生成，形如 eyJ0eXAiOiJKV1...
// 留空 = 不推送。填了之后设备才每秒往 HA 发数据。
#define HA_HOST         ""                 // 例："192.168.1.10"
#define HA_PORT         8123
#define HA_TOKEN        ""
#define HA_ENTITY       "sensor.pzem_c3"   // 设备推送到 HA 的实体 ID
#define HA_PUSH_MS      1000               // 推送周期，1000ms 即真实时

// --- 模式 1 需要的参数（HA_MODE=1 时才编译） ---
#define MQTT_HOST       "192.168.1.10"
#define MQTT_PORT       1883
#define MQTT_USER       ""
#define MQTT_PASS       ""
#define MQTT_BASE       "pzem/" DEVICE_ID
#define MQTT_DISC       "homeassistant"

// ---------------- PZEM-004T v3.0 ----------------
// 直连四根线：GND-GND、TX-GPIO5、RX-GPIO4、5V-3V3
// 关键：5V 脚要接 ESP32 的 3V3（不是 5V）。PZEM 的 TX 高电平是被这个脚的上拉
// 拉上去的，喂 3.3V 后 TX 就是 3.3V，不用任何分压电阻（详见 README 4.3）。
// 如果 3.3V 下读回 NaN（RX 方向推不动光耦），把板上 R8 那颗 1k 换成 470Ω，
// 或者退回 5V 供电 + 1k/2k 分压（README 4.4）。
#define PZEM_RX_PIN     5                // ESP32-C3 的 RX  <- PZEM TX（3V3 供电下直连）
#define PZEM_TX_PIN     4                // ESP32-C3 的 TX  -> PZEM RX（直连）
#define PZEM_ADDR       0x01             // 出厂默认 0x01
#define PZEM_BAUD       9600

// ---------------- 采样节奏 ----------------
#define SAMPLE_MS       1000             // 每 1 秒读一次 PZEM（看到 CRC 错误可调成 2000）
#define FLUSH_MIN       5                // 每 5 分钟把缓存写一次 flash

// ---------------- 存储容量 ----------------
#define CAP_1M          2880             // 1 分钟粒度，48 小时
#define CAP_1H          1440             // 1 小时粒度，60 天
#define CAP_1D          400              // 1 天粒度，400 天

// ---------------- 电价：广东东莞 居民生活用电「一户一表」阶梯电价 ----------------
// 依据《广东省东莞市居民、农业电价价目表》(2021-12-01 执行)
// 到户价已含重大水利工程建设基金 0.196875 分 + 水库移民后期扶持基金 0.67 分
#define PRICE_T1        0.58886875f   // 第一档 58.886875 分/kWh
#define PRICE_T2_ADD    0.05000f      // 第二档每度加价 0.05 元  → 0.63886875
#define PRICE_T3_ADD    0.30000f      // 第三档每度加价 0.30 元  → 0.88886875

// 阶梯电量基数（kWh / 户 / 月）
//   夏季标准 5 月 - 10 月：一档 0-260，二档 261-600，三档 601 及以上
//   非夏季   1-4、11-12 月：一档 0-200，二档 201-400，三档 401 及以上
#define TIER1_SUMMER    260.0f
#define TIER2_SUMMER    600.0f
#define TIER1_WINTER    200.0f
#define TIER2_WINTER    400.0f

// 「一户多人口」政策：一户 5 人及以上，各档基数每月 +100kWh（网页里可开关）
#define TIER_EXTRA_KWH  0.0f

// ---------------- 其它 ----------------
#define TZ_STR          "CST-8"          // 东八区；不在这时区的改成 "CET-1CEST,M3.5.0,M10.5.0/3" 之类

// 本地时区相对 UTC 的偏移（秒）。日桶切换必须用它，否则会在 UTC 0 点（北京 08:00）
// 才换日，导致「今日用电」从 08:00 起算。改 TZ_STR 时这里要同步改。
#define TZ_OFFSET_SEC   28800            // CST-8 = +8h
