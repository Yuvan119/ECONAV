# app.py
import os
import requests
from flask import Flask, request, jsonify
from flask_cors import CORS

app = Flask(__name__)
CORS(app)

# 👉 Replace with your ORS API key (or set ORS_KEY env var)
ORS_KEY = os.environ.get("ORS_KEY", "eyJvcmciOiI1YjNjZTM1OTc4NTExMTAwMDFjZjYyNDgiLCJpZCI6ImIzZTU3YzllNjEyZDRjOGVhYTI0OGI4Mjc5MjUyYjBkIiwiaCI6Im11cm11cjY0In0=")

ORS_DIR_URL = "https://api.openrouteservice.org/v2/directions/driving-car/geojson"
ORS_GEOCODE_URL = "https://api.openrouteservice.org/geocode/search"


def _route_payload(origin, dest, preference="recommended", with_alternatives=False):
    body = {
        "coordinates": [[origin["lon"], origin["lat"]], [dest["lon"], dest["lat"]]],
        "instructions": True,
        "preference": preference
    }
    if with_alternatives:
        body["alternative_routes"] = {
            "target_count": 2,   # ask for 2 routes
            "share_factor": 0.5, # lower => more different
            "weight_factor": 2   # penalize overlap
        }
    return body


def ors_route(origin, dest, preference="recommended"):
    """Fetch a single route with a given preference."""
    r = requests.post(
        ORS_DIR_URL,
        headers={"Authorization": ORS_KEY, "Content-Type": "application/json"},
        json=_route_payload(origin, dest, preference, with_alternatives=False),
        timeout=45
    )
    r.raise_for_status()
    gj = r.json()
    feat = gj["features"][0]
    summary = feat["properties"]["summary"]
    return {
        "geojson": feat,
        "distance_km": summary["distance"] / 1000.0,
        "duration_s": summary["duration"],
        "label": preference
    }


def ors_routes(origin, dest):
    """
    Try ORS alternative routes first (aiming for 2).
    If only one returns, add a 'shortest' as the second so we always have two.
    """
    r = requests.post(
        ORS_DIR_URL,
        headers={"Authorization": ORS_KEY, "Content-Type": "application/json"},
        json=_route_payload(origin, dest, "recommended", with_alternatives=True),
        timeout=45
    )
    r.raise_for_status()
    gj = r.json()
    feats = gj.get("features", [])

    routes = []
    for f in feats:
        s = f["properties"]["summary"]
        routes.append({
            "geojson": f,
            "distance_km": s["distance"] / 1000.0,
            "duration_s": s["duration"],
            "label": "recommended"
        })

    # Fallback: ensure there are 2
    if len(routes) < 2:
        try:
            alt = ors_route(origin, dest, preference="shortest")
            routes.append(alt)
        except Exception as e:
            print("[ERROR] fallback shortest route failed:", e)

    return routes[:2]


@app.route("/api/route", methods=["POST"])
def api_route():
    data = request.get_json(force=True)
    origin = data.get("origin")
    destination_text = data.get("destination_text", "").strip()

    if not origin or not destination_text:
        return jsonify({"error": "Missing origin or destination"}), 400

    # Geocode destination (India bias)
    try:
        g = requests.get(
            ORS_GEOCODE_URL,
            params={
                "api_key": ORS_KEY,
                "text": destination_text,
                "boundary.country": "IN"
            },
            timeout=20
        )
        g.raise_for_status()
        gj = g.json()
        feats = gj.get("features", [])
        if not feats:
            return jsonify({"error": "Destination not found"}), 404
        coords = feats[0]["geometry"]["coordinates"]
        dest = {"lon": coords[0], "lat": coords[1]}
    except Exception as e:
        print("[ERROR] Geocoding failed:", e)
        return jsonify({"error": "Geocoding failed"}), 500

    # Get two routes
    try:
        routes = ors_routes(origin, dest)
    except Exception as e:
        print("[ERROR] Routing failed:", e)
        return jsonify({"error": "Routing failed"}), 500

    if len(routes) < 2:
        return jsonify({"error": "Still could not find 2 routes"}), 500

    return jsonify({"routes": routes, "destination": dest})


if __name__ == "__main__":
    # Run: python app.py
    app.run(host="127.0.0.1", port=5000, debug=True)
