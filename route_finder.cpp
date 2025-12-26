# route_finder.py
import os
import requests

ORS_KEY = os.environ.get("ORS_KEY", "eyJvcmciOiI1YjNjZTM1OTc4NTExMTAwMDFjZjYyNDgiLCJpZCI6ImIzZTU3YzllNjEyZDRjOGVhYTI0OGI4Mjc5MjUyYjBkIiwiaCI6Im11cm11cjY0In0=")
ORS_DIR_URL = "https://api.openrouteservice.org/v2/directions/driving-car/geojson"
ORS_GEOCODE_URL = "https://api.openrouteservice.org/geocode/search"


def geocode_destination(text, country="IN"):
    r = requests.get(
        ORS_GEOCODE_URL,
        params={"api_key": ORS_KEY, "text": text, "boundary.country": country},
        timeout=20
    )
    r.raise_for_status()
    gj = r.json()
    feats = gj.get("features", [])
    if not feats:
        return None
    lon, lat = feats[0]["geometry"]["coordinates"]
    return {"lon": lon, "lat": lat}


def single_route(origin, dest, preference="recommended"):
    body = {
        "coordinates": [[origin["lon"], origin["lat"]], [dest["lon"], dest["lat"]]],
        "instructions": True,
        "preference": preference
    }
    r = requests.post(
        ORS_DIR_URL,
        headers={"Authorization": ORS_KEY, "Content-Type": "application/json"},
        json=body, timeout=45
    )
    r.raise_for_status()
    gj = r.json()
    feat = gj["features"][0]
    s = feat["properties"]["summary"]
    return {
        "geojson": feat,
        "distance_km": s["distance"] / 1000.0,
        "duration_s": s["duration"],
        "label": preference
    }


def two_routes(origin, dest):
    """Return two routes: try alternatives; fallback to shortest."""
    body = {
        "coordinates": [[origin["lon"], origin["lat"]], [dest["lon"], dest["lat"]]],
        "instructions": True,
        "preference": "recommended",
        "alternative_routes": {
            "target_count": 2,
            "share_factor": 0.5,
            "weight_factor": 2
        }
    }
    r = requests.post(
        ORS_DIR_URL,
        headers={"Authorization": ORS_KEY, "Content-Type": "application/json"},
        json=body, timeout=45
    )
    r.raise_for_status()
    gj = r.json()
    feats = gj.get("features", [])

    out = []
    for f in feats:
        s = f["properties"]["summary"]
        out.append({
            "geojson": f,
            "distance_km": s["distance"] / 1000.0,
            "duration_s": s["duration"],
            "label": "recommended"
        })

    if len(out) < 2:
        alt = single_route(origin, dest, preference="shortest")
        out.append(alt)

    return out[:2]
