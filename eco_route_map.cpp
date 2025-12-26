<!-- eco_route_map.html -->
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8"/>
  <title>Eco Nav — EV Optimized Navigation (India)</title>
  <meta name="viewport" content="width=device-width, initial-scale=1"/>
  <link rel="stylesheet" href="https://unpkg.com/leaflet/dist/leaflet.css"/>
  <style>
    html, body { height: 100%; margin: 0; font-family: system-ui, -apple-system, "Segoe UI", Roboto, Arial, sans-serif; }
    #app { display: grid; grid-template-columns: 360px 1fr; height: 100%; }
    #panel { background: #0b0f17; color: #e8f0ff; padding: 16px; overflow:auto; }
    #panel h1 { margin: 0 0 8px; font-size: 20px; }
    .muted { opacity: .8; font-size: 12px; margin-bottom: 12px; }
    label { display:block; margin: 10px 0 6px; font-weight: 600; }
    input, button { width: 100%; padding: 10px; border-radius: 12px; border: 1px solid #1f2a44; background:#0f1522; color:#e8f0ff; }
    input::placeholder{ color:#8aa0c7; }
    button { margin-top: 8px; background:#275efe; border:none; font-weight:700; cursor:pointer; }
    .row { display:grid; grid-template-columns: 1fr 1fr; gap:10px; }
    #stats { margin-top: 12px; background:#0f1522; border:1px solid #1f2a44; border-radius:12px; padding:10px; font-size:14px; }
    .routeStat { margin: 6px 0; padding: 8px; border-radius:8px; background:#121a29; }
    .routeStat strong { display:block; margin-bottom:4px; }
    .routeStat button { width:100%; margin-top:6px; }
    #map { height: 100%; width: 100%; }
    .legend { position: absolute; right: 16px; bottom: 16px; background: rgba(10,14,22,.92); color:#e8f0ff; padding:10px; border-radius:12px; border:1px solid #1f2a44; font-size:12px; }
    .marker-emoji { transform: translate(-50%, -50%); font-size: 18px; }
    .you-emoji { transform: translate(-50%, -50%); font-size: 20px; }
  </style>
</head>
<body>
<div id="app">
  <aside id="panel">
    <h1>Eco Nav</h1>
    <div class="muted">India EV navigation • Smart rerouting</div>

    <label>Destination</label>
    <input id="dest" placeholder="Enter destination (e.g., Palani)"/>

    <button id="plan">Plan Routes</button>

    <div id="stats">
      <div><strong>Status:</strong> <span id="status">Waiting for input</span></div>
      <div id="routeStats"></div>
      <div><strong>Speed:</strong> <span id="speed">—</span></div>
    </div>
  </aside>

  <div id="map"></div>
</div>

<div class="legend">
  🔵 Optimized Route • 🔴 Alternative Route
</div>

<script src="https://unpkg.com/leaflet/dist/leaflet.js"></script>
<script>
const API_BASE = "http://127.0.0.1:5000";

let map, youMarker, routeLayer, destMarker;
let allRoutes = [];
let routeLines = [];
let watchId = null;

function speak(t){ try{ speechSynthesis.speak(new SpeechSynthesisUtterance(t)); }catch(e){} }
function setStatus(s){ document.getElementById("status").textContent = s; }
function divIcon(html, cls="marker-emoji"){ return L.divIcon({className: cls, html, iconSize:[32,32], iconAnchor:[16,16]}); }

async function geolocate(){
  return new Promise((resolve,reject)=>{
    if (!navigator.geolocation){ return reject(new Error("Geolocation not supported")); }
    navigator.geolocation.getCurrentPosition(
      pos=>resolve({lat:pos.coords.latitude, lon:pos.coords.longitude}),
      err=>reject(err),
      {enableHighAccuracy:true, timeout:20000, maximumAge:0}
    );
  });
}

function clearLayers(){
  if (routeLayer){ map.removeLayer(routeLayer); routeLayer=null; }
  if (destMarker){ map.removeLayer(destMarker); destMarker=null; }
  routeLines = [];
}

async function planRoute(){
  setStatus("Finding your exact location…");
  let origin;
  try { origin = await geolocate(); }
  catch { setStatus("Location blocked or unavailable."); return; }

  setStatus("Planning routes…");
  const body = { origin, destination_text: document.getElementById("dest").value };

  try{
    const res = await fetch(`${API_BASE}/api/route`, {
      method:"POST", headers:{"Content-Type":"application/json"},
      body:JSON.stringify(body)
    });
    const data = await res.json();
    if (!res.ok){ setStatus(data.error || "Route error"); return; }

    clearLayers();
    routeLayer = L.layerGroup().addTo(map);
    allRoutes = data.routes || [];

    allRoutes.forEach((r, idx) => {
      // ORS GeoJSON feature stored under r.geojson
      const coords = r.geojson.geometry.coordinates.map(c => [c[1], c[0]]);
      const color = idx === 0 ? "blue" : "red";
      const line = L.polyline(coords, {weight:5, opacity:.8, color}).addTo(routeLayer);
      routeLines.push(line);
      if (idx === 0) map.fitBounds(line.getBounds(), {padding:[20,20]});
    });

    destMarker = L.marker([data.destination.lat, data.destination.lon], { icon: divIcon("🛸") }).addTo(map);

    // Sidebar stats for BOTH routes
    const statsEl = document.getElementById("routeStats");
    statsEl.innerHTML = "";
    allRoutes.forEach((r, idx)=>{
      const eta = formatETA(r.duration_s);
      const label = idx === 0 ? "Optimized Route (Blue)" : (r.label === "shortest" ? "Alternative (Shortest) (Red)" : "Alternative Route (Red)");
      const div = document.createElement("div");
      div.className = "routeStat";
      div.innerHTML = `<strong>${label}</strong> Distance: ${r.distance_km.toFixed(1)} km<br>ETA: ${eta}`;
      const btn = document.createElement("button");
      btn.textContent = "Navigate this route";
      btn.onclick = () => startNavigation(idx);
      div.appendChild(btn);
      statsEl.appendChild(div);
    });

    setStatus("Routes ready. Choose a route.");
    speak("Routes ready. Choose a route.");
  }catch(e){
    console.error(e);
    setStatus("Error planning routes");
  }
}

function highlightRoute(idx){
  routeLines.forEach((line, i) => {
    if (i === idx) line.setStyle({weight:7, opacity:1});
    else line.setStyle({weight:4, opacity:0.35});
  });
}

function startNavigation(idx){
  if (!allRoutes.length) return;
  highlightRoute(idx);
  const chosen = idx === 0 ? "optimized" : (allRoutes[idx].label === "shortest" ? "shortest alternative" : "alternative");
  setStatus(`Navigating on ${chosen} route…`);
  speak(`Navigation started on ${chosen} route.`);

  if (watchId) { navigator.geolocation.clearWatch(watchId); watchId = null; }
  watchId = navigator.geolocation.watchPosition(pos=>{
    const { latitude, longitude, speed } = pos.coords;
    if (!youMarker) youMarker = L.marker([latitude, longitude], { icon: divIcon("🧭", "you-emoji") }).addTo(map);
    youMarker.setLatLng([latitude, longitude]);
    document.getElementById("speed").textContent = `${(speed*3.6 || 0).toFixed(1)} km/h`;
  }, _ => setStatus("Location lost…"), {enableHighAccuracy:true, timeout:12000, maximumAge:1000});
}

function formatETA(seconds){
  if (seconds == null || !isFinite(seconds)) return "—";
  if (seconds < 60) return `${Math.round(seconds)}s`;
  const m = Math.round(seconds / 60);
  if (m < 60) return `${m} min`;
  const h = Math.floor(m / 60);
  const mm = m % 60;
  return mm ? `${h} hr ${mm} min` : `${h} hr`;
}

function initMap(){
  map = L.map("map").setView([20.5937, 78.9629], 5); // India view
  L.tileLayer("https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png", {attribution:"© OpenStreetMap"}).addTo(map);
}

initMap();
document.getElementById("plan").addEventListener("click", planRoute);
</script>
</body>
</html>
