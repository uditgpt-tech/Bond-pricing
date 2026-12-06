#ifndef YUBI_WEB_UI_HPP
#define YUBI_WEB_UI_HPP

#include <cstddef>

namespace yubi {

inline const char* const* get_web_ui_chunks(std::size_t& count) {
    static const char* const kChunks[] = {
R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>Yubi High-Precision Bond Pricing Engine</title>
<style>
  :root {
    --bg: #0b1020; --panel: #131a2e; --border: #232d4b;
    --text: #e6ecff; --muted: #8b98bd; --accent: #4f8cff;
    --accent2: #22d3ee; --green: #34d399; --amber: #fbbf24;
  }
  * { box-sizing: border-box; }
  body {
    margin: 0; font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif;
    background: var(--bg); color: var(--text); padding: 20px;
  }
  header {
    max-width: 1240px; margin: 0 auto 18px; display: flex; flex-wrap: wrap;
    justify-content: space-between; align-items: center; gap: 12px;
    border-bottom: 1px solid var(--border); padding-bottom: 12px;
  }
  h1 { margin: 0; font-size: 20px; font-weight: 700; }
  .badge {
    background: rgba(79,140,255,0.14); color: var(--accent2);
    border: 1px solid rgba(34,211,238,0.3); padding: 4px 10px;
    border-radius: 999px; font-size: 12px; font-weight: 600;
  }
  .grid {
    max-width: 1240px; margin: 0 auto;
    display: grid; grid-template-columns: 360px 1fr; gap: 18px;
  }
  @media (max-width: 900px) { .grid { grid-template-columns: 1fr; } }
  .card {
    background: var(--panel); border: 1px solid var(--border);
    border-radius: 12px; padding: 16px;
  }
  .card h2 {
    margin: 0 0 12px; font-size: 14px; text-transform: uppercase;
    letter-spacing: 0.06em; color: var(--muted);
  }
  .presets { display: flex; flex-wrap: wrap; gap: 6px; margin-bottom: 12px; }
  .preset-btn {
    background: #1b2542; color: var(--text); border: 1px solid var(--border);
    border-radius: 6px; padding: 5px 9px; font-size: 12px; cursor: pointer;
  }
  .preset-btn:hover { border-color: var(--accent); color: var(--accent2); }
  .form-grid { display: grid; grid-template-columns: 1fr 1fr; gap: 10px; }
  .field { display: flex; flex-direction: column; gap: 4px; }
  .field.full { grid-column: 1 / -1; }
  label { font-size: 11px; color: var(--muted); font-weight: 600; }
  input, select {
    background: #0d1426; color: var(--text); border: 1px solid var(--border);
    border-radius: 6px; padding: 7px 9px; font-size: 13px; width: 100%;
  }
  input[type="range"] { padding: 0; }
  .btn-primary {
    margin-top: 12px; width: 100%; background: var(--accent); color: #fff;
    border: none; border-radius: 8px; padding: 10px; font-size: 14px;
    font-weight: 600; cursor: pointer;
  }
  .btn-primary:hover { filter: brightness(1.1); }
  .kpis {
    display: grid; grid-template-columns: repeat(auto-fit, minmax(150px, 1fr));
    gap: 10px; margin-bottom: 16px;
  }
  .kpi {
    background: #0d1426; border: 1px solid var(--border);
    border-radius: 8px; padding: 10px 12px;
  }
  .kpi .k { font-size: 11px; color: var(--muted); }
  .kpi .v { font-size: 18px; font-weight: 700; margin-top: 4px; font-variant-numeric: tabular-nums; }
  .v.green { color: var(--green); }
  .v.cyan { color: var(--accent2); }
  .v.amber { color: var(--amber); }
  .err {
    display: none; background: rgba(239,68,68,0.15); border: 1px solid #ef4444;
    color: #fca5a5; padding: 8px 10px; border-radius: 6px; font-size: 12px; margin-top: 10px;
  }
  table { width: 100%; border-collapse: collapse; font-size: 12.5px; margin-top: 8px; }
  th, td { padding: 8px 6px; border-bottom: 1px solid var(--border); text-align: right; font-variant-numeric: tabular-nums; }
  th:first-child, td:first-child { text-align: left; }
  th { color: var(--muted); font-weight: 600; font-size: 11px; text-transform: uppercase; }
  svg { width: 100%; height: 220px; background: #0d1426; border: 1px solid var(--border); border-radius: 8px; }
</style>
</head>
)HTML",
R"HTML(<body>
<header>
  <div>
    <h1>Yubi High-Precision Bond Pricing Engine</h1>
    <div style="font-size:12px;color:var(--muted);margin-top:3px;">
      Deterministic C++14 Core &bull; 80-bit Extended Decimal &bull; Neumaier Summation
    </div>
  </div>
  <div class="badge" id="latencyBadge">C++ Engine Ready</div>
</header>

<div class="grid">
  <div class="card">
    <h2>Term Sheet &amp; Market Inputs</h2>
    <div class="presets">
      <button class="preset-btn" onclick="loadPreset('YUBI')">YUBI-CORP-2030</button>
      <button class="preset-btn" onclick="loadPreset('GSEC')">IN-GSEC-2032</button>
      <button class="preset-btn" onclick="loadPreset('UST')">US-UST-2029</button>
      <button class="preset-btn" onclick="loadPreset('TBILL')">US-TBILL-MM</button>
    </div>
    <div class="form-grid">
      <div class="field full"><label>Bond ID</label><input id="bond_id" value="YUBI-CORP-2030"></div>
      <div class="field"><label>Issue Date</label><input id="issue" type="date" value="2025-01-15"></div>
      <div class="field"><label>Maturity Date</label><input id="maturity" type="date" value="2030-01-15"></div>
      <div class="field"><label>Settlement Date</label><input id="settle" type="date" value="2026-12-06"></div>
      <div class="field"><label>Face Value</label><input id="face" type="number" step="0.01" value="1000"></div>
      <div class="field"><label>Coupon Rate (%)</label><input id="coupon" type="number" step="0.01" value="8.50"></div>
      <div class="field">
        <label>Frequency</label>
        <select id="freq">
          <option value="1">Annual (1)</option>
          <option value="2" selected>Semi-Annual (2)</option>
          <option value="4">Quarterly (4)</option>
          <option value="12">Monthly (12)</option>
        </select>
      </div>
      <div class="field full">
        <label>Day-Count Convention</label>
        <select id="conv">
          <option value="30/360" selected>30/360 (US)</option>
          <option value="30E/360">30E/360 (Eurobond)</option>
          <option value="ACT/365F">ACT/365F</option>
          <option value="ACT/360">ACT/360</option>
          <option value="ACT/ACT-ISDA">ACT/ACT-ISDA</option>
        </select>
      </div>
      <div class="field full">
        <label>Yield to Maturity (YTM): <span id="ytmLabel">7.80%</span></label>
        <input id="ytmSlider" type="range" min="0" max="20" step="0.05" value="7.80" oninput="syncYtm(this.value)">
        <input id="ytm" type="number" step="0.01" value="7.80" oninput="syncSlider(this.value)">
      </div>
    </div>
    <button class="btn-primary" onclick="evaluateBond()">Price Bond</button>
    <div class="err" id="errBox"></div>
  </div>

  <div style="display:flex;flex-direction:column;gap:18px;">
    <div class="card">
      <h2>Valuation &amp; Risk Sensitivities</h2>
      <div class="kpis">
        <div class="kpi"><div class="k">Clean Price</div><div class="v green" id="kClean">-</div></div>
        <div class="kpi"><div class="k">Accrued Interest</div><div class="v" id="kAccrued">-</div></div>
        <div class="kpi"><div class="k">Dirty Price</div><div class="v cyan" id="kDirty">-</div></div>
        <div class="kpi"><div class="k">Modified Duration</div><div class="v" id="kModDur">-</div></div>
        <div class="kpi"><div class="k">Convexity</div><div class="v" id="kConv">-</div></div>
        <div class="kpi"><div class="k">DV01</div><div class="v" id="kDv01">-</div></div>
        <div class="kpi"><div class="k">Price Elasticity (PED)</div><div class="v amber" id="kPed">-</div></div>
      </div>
      <h2>Price-Yield Convexity Curve (0% &ndash; 20% YTM)</h2>
      <svg id="curveSvg" viewBox="0 0 760 220"></svg>
    </div>

    <div class="card">
      <h2>Sample Market Portfolio (data/sample_bonds.csv)</h2>
      <div style="overflow-x:auto;">
        <table>
          <thead>
            <tr>
              <th>Bond ID</th><th>Conv</th><th>Clean</th><th>Accrued</th>
              <th>Dirty</th><th>ModDur</th><th>Convx</th><th>DV01</th><th>PED</th>
            </tr>
          </thead>
          <tbody id="sampleBody"></tbody>
        </table>
      </div>
    </div>
  </div>
</div>
)HTML",
R"HTML(<script>
const PRESETS = {
  YUBI:  {id:'YUBI-CORP-2030', issue:'2025-01-15', mat:'2030-01-15', settle:'2026-12-06', face:1000, coupon:8.50, freq:2, conv:'30/360', ytm:7.80},
  GSEC:  {id:'IN-GSEC-2032',   issue:'2024-06-01', mat:'2032-06-01', settle:'2026-12-06', face:100,  coupon:7.18, freq:2, conv:'ACT/365F', ytm:7.80},
  UST:   {id:'US-UST-2029',    issue:'2024-02-29', mat:'2029-02-28', settle:'2026-12-06', face:100,  coupon:4.25, freq:2, conv:'ACT/ACT-ISDA', ytm:7.80},
  TBILL: {id:'US-TBILL-MM',    issue:'2026-06-15', mat:'2027-06-15', settle:'2026-12-06', face:100000, coupon:0.00, freq:1, conv:'ACT/360', ytm:4.65}
};

function loadPreset(k) {
  const p = PRESETS[k];
  document.getElementById('bond_id').value = p.id;
  document.getElementById('issue').value = p.issue;
  document.getElementById('maturity').value = p.mat;
  document.getElementById('settle').value = p.settle;
  document.getElementById('face').value = p.face;
  document.getElementById('coupon').value = p.coupon;
  document.getElementById('freq').value = p.freq;
  document.getElementById('conv').value = p.conv;
  syncYtm(p.ytm);
}
function syncYtm(v) {
  document.getElementById('ytm').value = v;
  document.getElementById('ytmLabel').textContent = Number(v).toFixed(2) + '%';
  evaluateBond();
}
function syncSlider(v) {
  document.getElementById('ytmSlider').value = v;
  document.getElementById('ytmLabel').textContent = Number(v).toFixed(2) + '%';
  evaluateBond();
}
function buildQuery() {
  const params = new URLSearchParams({
    bond_id: document.getElementById('bond_id').value,
    issue: document.getElementById('issue').value,
    maturity: document.getElementById('maturity').value,
    settle: document.getElementById('settle').value,
    face: document.getElementById('face').value,
    coupon: String(Number(document.getElementById('coupon').value) / 100),
    freq: document.getElementById('freq').value,
    conv: document.getElementById('conv').value,
    ytm: String(Number(document.getElementById('ytm').value) / 100)
  });
  return params.toString();
}
function renderCurve(points, currentYtm, currentDirty) {
  const svg = document.getElementById('curveSvg');
  if (!points.length) { svg.innerHTML = ''; return; }
  const W = 760, H = 220, padL = 62, padR = 20, padT = 18, padB = 30;
  const minP = Math.min(...points.map(p => p.dirty));
  const maxP = Math.max(...points.map(p => p.dirty));
  const spanP = Math.max(maxP - minP, 1e-6);
  const x = y => padL + (y / 0.20) * (W - padL - padR);
  const y = p => padT + (1 - (p - minP) / spanP) * (H - padT - padB);
  let d = points.map((pt, i) => (i === 0 ? 'M' : 'L') + x(pt.ytm).toFixed(1) + ' ' + y(pt.dirty).toFixed(1)).join(' ');
  const cx = x(currentYtm).toFixed(1), cy = y(currentDirty).toFixed(1);
  svg.innerHTML =
    `<line x1="${padL}" y1="${H-padB}" x2="${W-padR}" y2="${H-padB}" stroke="#2b375b" />` +
    `<line x1="${padL}" y1="${padT}" x2="${padL}" y2="${H-padB}" stroke="#2b375b" />` +
    `<path d="${d}" fill="none" stroke="#22d3ee" stroke-width="2.5" />` +
    `<circle cx="${cx}" cy="${cy}" r="5" fill="#fbbf24" />` +
    `<text x="${padL+6}" y="${padT+12}" fill="#8b98bd" font-size="11">Max: ${maxP.toFixed(2)}</text>` +
    `<text x="${padL+6}" y="${H-padB-6}" fill="#8b98bd" font-size="11">Min: ${minP.toFixed(2)}</text>` +
    `<text x="${W-90}" y="${H-8}" fill="#8b98bd" font-size="11">YTM (0%–20%)</text>`;
}
async function evaluateBond() {
  const errBox = document.getElementById('errBox');
  errBox.style.display = 'none';
  try {
    const q = buildQuery();
    const [rPrice, rCurve] = await Promise.all([
      fetch('/api/price?' + q),
      fetch('/api/curve?' + q)
    ]);
    const pData = await rPrice.json();
    if (!rPrice.ok) throw new Error(pData.error || 'Pricing failed');
    document.getElementById('kClean').textContent = pData.clean_price.toFixed(6);
    document.getElementById('kAccrued').textContent = pData.accrued_interest.toFixed(6);
    document.getElementById('kDirty').textContent = pData.dirty_price.toFixed(6);
    document.getElementById('kModDur').textContent = pData.modified_duration.toFixed(6);
    document.getElementById('kConv').textContent = pData.convexity.toFixed(6);
    document.getElementById('kDv01').textContent = pData.dv01.toFixed(6);
    document.getElementById('kPed').textContent = pData.ped.toFixed(6);
    document.getElementById('latencyBadge').textContent = 'Engine: ' + pData.compute_ns.toFixed(0) + ' ns';
    const cData = await rCurve.json();
    if (rCurve.ok) renderCurve(cData.points, Number(document.getElementById('ytm').value)/100, pData.dirty_price);
  } catch (e) {
    errBox.textContent = e.message;
    errBox.style.display = 'block';
  }
}
async function loadSamples() {
  const res = await fetch('/api/sample');
  const data = await res.json();
  document.getElementById('sampleBody').innerHTML = data.rows.map(r =>
    `<tr><td>${r.bond_id}</td><td>${r.convention}</td><td>${r.clean_price.toFixed(4)}</td>` +
    `<td>${r.accrued_interest.toFixed(4)}</td><td>${r.dirty_price.toFixed(4)}</td>` +
    `<td>${r.modified_duration.toFixed(4)}</td><td>${r.convexity.toFixed(4)}</td>` +
    `<td>${r.dv01.toFixed(4)}</td><td>${r.ped.toFixed(4)}</td></tr>`
  ).join('');
}
loadSamples();
evaluateBond();
</script>
</body>
</html>
)HTML"
    };
    count = sizeof(kChunks) / sizeof(kChunks[0]);
    return kChunks;
}

}  // namespace yubi

#endif  // YUBI_WEB_UI_HPP
