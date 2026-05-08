#ifndef INDEX_H
#define INDEX_H

const char* htmlPage = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Auto Monitor 板控中心</title>
  <style>
    body { font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif; background-color: #121212; color: #ffffff; text-align: center; padding: 20px; }
    h1 { font-weight: 300; }
    .distance-display { font-size: 6rem; font-weight: bold; margin: 20px 0; color: #4CAF50; transition: color 0.3s; }
    .warning { color: #f44336; }
    .control-panel { max-width: 400px; margin: 0 auto; background: #1e1e1e; border-radius: 12px; padding: 20px; box-shadow: 0 4px 6px rgba(0,0,0,0.3); }
    .toggle-row { display: flex; justify-content: space-between; align-items: center; margin-bottom: 20px; font-size: 1.2rem; }
    /* Toggle Switch CSS */
    .switch { position: relative; display: inline-block; width: 60px; height: 34px; }
    .switch input { opacity: 0; width: 0; height: 0; }
    .slider { position: absolute; cursor: pointer; top: 0; left: 0; right: 0; bottom: 0; background-color: #555; transition: .4s; border-radius: 34px; }
    .slider:before { position: absolute; content: ""; height: 26px; width: 26px; left: 4px; bottom: 4px; background-color: white; transition: .4s; border-radius: 50%; }
    input:checked + .slider { background-color: #2196F3; }
    input:checked + .slider:before { transform: translateX(26px); }
    hr { border: 1px solid #333; margin: 25px 0 15px 0; }
    .btn-save { width: 100%; padding: 12px; font-size: 1.1rem; background: #2196F3; color: white; border: none; border-radius: 5px; cursor: pointer; font-weight: bold; transition: background 0.2s; }
    .btn-save:hover { background: #1976D2; }
    .input-box { width: 80px; padding: 5px; font-size: 1.1rem; text-align: center; border-radius: 5px; border: 1px solid #ccc; background: #f9f9f9; color: #333; font-weight: bold; }
  </style>
</head>
<body>
  <h1>即時監控儀表板</h1>
  
  <div class="distance-display" id="distanceVal">-- cm</div>
  <p id="personStatus" style="font-size: 1.2rem; color: #aaa;">等待感測器資料...</p>

  <br>

  <div class="control-panel">
    <div class="toggle-row">
      <span id="wakeLabel">自動喚醒 (小於 55cm)</span>
      <label class="switch">
        <input type="checkbox" id="wakeToggle" onchange="toggleSetting('wake', this.checked)">
        <span class="slider"></span>
      </label>
    </div>
    <div class="toggle-row">
      <span id="sleepLabel">自動熄屏 (離開 5秒)</span>
      <label class="switch">
        <input type="checkbox" id="sleepToggle" onchange="toggleSetting('sleep', this.checked)">
        <span class="slider"></span>
      </label>
    </div>

    <!-- 進階設定區塊 -->
    <hr>
    <div style="text-align: left; margin-bottom: 15px; color: #aaa; font-size: 0.9rem;">進階控制參數</div>
    
    <div class="toggle-row">
      <span>觸發距離 (cm)</span>
      <input type="number" id="distInput" class="input-box" min="10" max="400">
    </div>
    <div class="toggle-row">
      <span>延遲關閉 (秒)</span>
      <input type="number" id="delayInput" class="input-box" min="1" max="60">
    </div>
    
    <button class="btn-save" onclick="saveConfig()">儲存進階設定</button>

  </div>

  <script>
    let currentThreshold = 55;

    // 初始載入設定狀態
    fetch('/api/settings').then(res => res.json()).then(data => {
      document.getElementById('wakeToggle').checked = data.enableAutoWake;
      document.getElementById('sleepToggle').checked = data.enableAutoSleep;
      
      document.getElementById('distInput').value = data.distanceThreshold_CM;
      document.getElementById('delayInput').value = data.awayDelay_SEC;
      
      currentThreshold = data.distanceThreshold_CM;
      updateUI_Text(data.distanceThreshold_CM, data.awayDelay_SEC);
    });

    // 動態更新畫面的標籤文字
    function updateUI_Text(dist, delay) {
      document.getElementById('wakeLabel').innerText = `自動喚醒 (小於 ${dist}cm)`;
      document.getElementById('sleepLabel').innerText = `自動熄屏 (離開 ${delay}秒)`;
    }

    // 切換自動機制開關
    function toggleSetting(type, state) {
      fetch(`/api/toggle?type=${type}&state=${state ? 1 : 0}`);
    }

    // 儲存進階設定
    function saveConfig() {
      const dist = document.getElementById('distInput').value;
      const delay = document.getElementById('delayInput').value;
      
      if (dist < 10 || dist > 400 || delay < 1 || delay > 60) {
        alert("請輸入合理的範圍\n距離: 10~400 cm\n秒數: 1~60 秒");
        return;
      }

      const formData = new URLSearchParams();
      formData.append("dist", dist);
      formData.append("delay", delay);

      fetch('/api/config', {
        method: 'POST',
        headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
        body: formData.toString()
      }).then(res => {
        if(res.ok) {
          alert("設定儲存成功！");
          currentThreshold = dist;
          updateUI_Text(dist, delay);
        } else {
          alert("儲存失敗！");
        }
      }).catch(err => alert("網路錯誤：" + err));
    }

    // 每 500ms 刷新距離資料
    setInterval(() => {
      fetch('/api/data')
        .then(res => res.json())
        .then(data => {
          const distDiv = document.getElementById('distanceVal');
          const statusDiv = document.getElementById('personStatus');
          
          if (data.distance < 900) {
              distDiv.innerText = data.distance + " cm";
              if (data.distance <= currentThreshold) {
                distDiv.className = "distance-display";
                statusDiv.innerText = "狀態：人在座位上 (觸發範圍內)";
              } else {
                distDiv.className = "distance-display warning";
                statusDiv.innerText = "狀態：無人 (已超出可視範圍)";
              }
          } else {
              distDiv.innerText = "OUT";
              distDiv.className = "distance-display warning";
              statusDiv.innerText = "無法取得感測器回波，可能距離過遠";
          }
        })
        .catch(err => console.log(err));
    }, 500);
  </script>
</body>
</html>
)rawliteral";

#endif
