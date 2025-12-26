<!-- EcoRoute.html -->
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8"/>
  <title>EcoRoute — Dual Route Planner</title>
  <meta name="viewport" content="width=device-width, initial-scale=1"/>
  <link rel="stylesheet" href="https://unpkg.com/leaflet/dist/leaflet.css"/>
  <style>
    html, body { height: 100%; margin:0; font-family: system-ui, -apple-system, "Segoe UI", Roboto, Arial, sans-serif; }
    #app { display:grid; grid-template-columns: 360px 1fr; height:100%; }
    #panel { background:#0b0f17; color:#e8f0ff; padding:16px; overflow:auto; }
    .muted { opacity:.8; font-size:12px; margin-bottom:8px; }
    input, button { width:100%; padding:10px; border-radius:12px; border:1px solid #1f2a44; background:#0f1522; color:#e8f0ff; }
    button { margin-top:8px; background:#275efe; border:none; font-weight:700; cursor:pointer; }
    #stats { margin-top:12px; background:#0f1522; border:1px solid #1f2a44; border-radius:12px; padding:10px; font-size:14px; }
    .routeStat { margin:6px 0; padding:8px; border-radius:8px; background:#121a29; }
    .routeStat button { width:100%; margin-top:6px; }
    #map { height:100%; width:100%; }
    .legend { position:absolute; right:16px; bottom:16px; background:rgba(10,14,22,.92); color:#e8f0ff; padding:10px; border-radius:12px; border:1px solid #1f2a44; font-size:12px; }
  </style>
</head>
<body>
<div id="app">
  <aside id="panel">
    <h2 style="margin:0 0 6px">EcoRoute</h2>
    <div class="muted">Dual Route Planner — Optimized & Alternative</div>
    <input id="dest" placeholder="Enter destination"/>
    <button id="plan">Plan Routes</button>
    <div id="stats">
      <div><strong>Status:</strong> <span id="status">Waiting…</span></div>
      <div id="routeStats"></div>
      <div><strong>Speed:</strong> <span id="speed">—</span></div>
    </div>
  </aside>
  <div id="map"></div>
</div>
<div class="legend">🔵 Optimized • 🔴 Alternative</div>

<script src="https://unpkg.com/leaflet/dist/leaflet.js"></script>
<script>
const API_BASE = "http://127.0.0.1:5000";
let map, you, layer, destMark, lines=[], routes=[], watchId=null;

function setStatus(s){ document.getElementById("status").textContent=s; }
function divIcon(html){ return L.divIcon({className:"marker-emoji", html, iconSize:[32,32], iconAnchor:[16,16]}); }

async function geolocate(){
  return new Promise((res,rej)=>navigator.geolocation.getCurrentPosition(
    p=>res({lat:p.coords.latitude, lon:p.coords.longitude}),
    e=>rej(e), {enableHighAccuracy:true, timeout:20000, maximumAge:0}
  ));
}

function clear(){
  if (layer){ map.removeLayer(layer); layer=null; }
  if (destMark){ map.removeLayer(destMark); destMark=null; }
  lines=[];
}

async function plan(){
  setStatus("Locating…");
  let origin; try{ origin=await geolocate(); }catch{ setStatus("Location blocked"); return; }
  setStatus("Routing…");
  const body={origin, destination_text:document.getElementById("dest").value};
  const res=await fetch(`${API_BASE}/api/route`, {method:"POST", headers:{"Content-Type":"application/json"}, body:JSON.stringify(body)});
  const data=await res.json();
  if (!res.ok){ setStatus(data.error||"Route error"); return; }

  clear();
  layer=L.layerGroup().addTo(map);
  routes=data.routes||[];
  routes.forEach((r,i)=>{
    const coords=r.geojson.geometry.coordinates.map(c=>[c[1],c[0]]);
    const color=i===0?"blue":"red";
    const pl=L.polyline(coords,{weight:5,opacity:.8,color}).addTo(layer);
    lines.push(pl);
    if (i===0) map.fitBounds(pl.getBounds(),{padding:[20,20]});
  });
  destMark=L.marker([data.destination.lat,data.destination.lon],{icon:divIcon("🛸")}).addTo(map);

  const box=document.getElementById("routeStats"); box.innerHTML="";
  routes.forEach((r,i)=>{
    const div=document.createElement("div");
    div.className="routeStat";
    const label=i===0?"Optimized Route (Blue)":(r.label==="shortest"?"Alternative (Shortest) (Red)":"Alternative Route (Red)");
    div.innerHTML=`<strong>${label}</strong> Distance: ${r.distance_km.toFixed(1)} km<br>ETA: ${eta(r.duration_s)}`;
    const btn=document.createElement("button"); btn.textContent="Navigate this route";
    btn.onclick=()=>nav(i); div.appendChild(btn); box.appendChild(div);
  });

  setStatus("Routes ready.");
}

function eta(s){ if(!isFinite(s)) return "—"; const m=Math.round(s/60); if(m<60)return m+" min"; const h=Math.floor(m/60),mm=m%60; return mm?`${h} hr ${mm} min`:`${h} hr`; }
function highlight(i){ lines.forEach((ln,idx)=>ln.setStyle({weight:idx===i?7:4,opacity:idx===i?1:0.35})); }

function nav(i){
  highlight(i);
  if (watchId) { navigator.geolocation.clearWatch(watchId); watchId=null; }
  watchId = navigator.geolocation.watchPosition(p=>{
    const {latitude,longitude,speed}=p.coords;
    if(!you) you=L.marker([latitude,longitude],{icon:divIcon("🧭")}).addTo(map);
    you.setLatLng([latitude,longitude]);
    document.getElementById("speed").textContent=`${(speed*3.6||0).toFixed(1)} km/h`;
  });
  setStatus(`Navigating on ${i===0?"optimized":"alternative"} route…`);
}

function init(){ map=L.map("map").setView([20.6,78.9],5); L.tileLayer("https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png",{attribution:"© OpenStreetMap"}).addTo(map); }
init();
document.getElementById("plan").addEventListener("click", plan);
</script>
</body>
</html>
