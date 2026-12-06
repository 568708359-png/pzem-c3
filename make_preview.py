import re, pathlib, sys

root = pathlib.Path(__file__).parent
src = (root / "webui.h").read_text(encoding="utf-8")

MOCK = """<script>
(function(){
  var RANGES = {
    '1h':[3600,60,'W'], '6h':[21600,60,'W'], '24h':[86400,120,'W'],
    '48h':[172800,300,'W'], '7d':[604800,3600,'kWh'],
    '30d':[2592000,10800,'kWh'], '60d':[5184000,21600,'kWh'], '1y':[31536000,86400,'kWh']
  };
  var E0 = 1283405;
  var APMODE = location.hash === '#ap';
  function now(){ return Math.floor(Date.now()/1000); }
  function pwr(ts){
    var h = (ts % 86400) / 3600;
    var shape = 260 + 620*Math.exp(-Math.pow((h-19.2)/2.6,2)) + 380*Math.exp(-Math.pow((h-8.0)/2.2,2)) + 90;
    var wob = 120*Math.sin(ts/53) + 70*Math.sin(ts/11.7);
    return Math.max(0, shape + wob);
  }
  function live(){
    var t = now();
    var p = pwr(t) + Math.random()*30;
    var ewh = E0 + (t % 86400) * 0.42;
    var mkwh = 168.4 + (t % 3600) * 0.00012;
    return {
      v: 232.4 + Math.sin(t/30)*1.8 + Math.random()*0.4,
      a: p/232, p: p, pf: 0.97 + Math.random()*0.02,
      f: 50 + Math.random()*0.06, e: ewh/1000,
      today: (t % 86400) * 0.42 / 1000,
      cost: (t % 86400) * 0.42 / 1000 * 0.5889,
      mkwh: mkwh, mcost: mkwh * 0.5889,
      tier: mkwh <= 260 ? 1 : (mkwh <= 600 ? 2 : 3),
      t1: 260, t2: 600, summer: 1, rate: 0.5889, extra: 0,
      pmax: 1984, ok: true, alarm: false,
      rssi: -58, up: 86420, heap: 121344,
      n: 43210, err: 0, ip: '192.168.1.86', fs: 78, pok: 43210, perr: 0, mode: 0,
      ap: APMODE ? 1 : 0, ssid: APMODE ? 'PZEM-C3-Setup' : 'MyHome'
    };
  }
  function hist(r){
    var cfg = RANGES[r] || RANGES['24h'];
    var span = cfg[0], step = cfg[1], u = cfg[2];
    var t1 = now(); var t0 = Math.floor((t1-span)/step)*step;
    var n = Math.floor((t1-t0)/step)+1; if(n>720) n=720;
    var v = [];
    for(var i=0;i<n;i++){
      var ts = t0 + i*step;
      if(u==='W') v.push(Math.round(pwr(ts)*10)/10);
      else v.push(Math.round(pwr(ts)*step/3600/1000*100)/100);
    }
    return {r:r, u:u, step:step, t0:t0, v:v};
  }
  window.fetch = function(url){
    var body;
    var u = String(url);
    if(u.indexOf('/api/history') === 0){
      body = hist((u.split('r=')[1] || '24h'));
    } else if(u.indexOf('/api/config') === 0){
      body = {ok:1, fw:'1.2.2', dev:'pzem-c3', addr:1, extra:0, summer:1, t1:260, t2:600,
              fsUsed:79872, fsTotal:1048576};
    } else if(u.indexOf('/api/wifi') === 0){
      body = {ap:APMODE?1:0, ssid:APMODE?'PZEM-C3-Setup':'MyHome',
              saved:'MyHome', ip:APMODE?'192.168.4.1':'192.168.1.86',
              rssi:APMODE?0:-58, host:'pzem-c3'};
    } else if(u.indexOf('/api/ha') === 0){
      body = {host:'192.168.1.10', port:8123, entity:'sensor.pzem_c3',
              hasToken:1, mode:0, ok:43210, err:0};
    } else {
      body = live();
    }
    return new Promise(function(res){
      setTimeout(function(){ res({ok:true, json:function(){ return body; }}); }, 30);
    });
  };
  window.confirm = function(){ return true; };
})();
</script>"""

PAGES = [("INDEX_HTML", "preview.html"), ("SETUP_HTML", "setup_preview.html")]

for macro, outname in PAGES:
    m = re.search(r'static const char ' + macro + r'\[\] PROGMEM = R"ST?\((.*?)\)ST?";', src, re.S)
    if not m:
        m = re.search(r'static const char ' + macro + r'\[\] PROGMEM = R"(?:UI|ST)\((.*?)\)(?:UI|ST)";', src, re.S)
    if not m:
        sys.exit("未找到 " + macro)
    html = m.group(1).replace("<body>", "<body>\n" + MOCK, 1)
    out = root / outname
    out.write_text(html, encoding="utf-8")
    print("已生成", outname, len(html), "字符")
