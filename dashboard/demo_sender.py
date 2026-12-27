"""Send clearly synthetic sample readings to the local dashboard API."""

import json
import time
from urllib.error import URLError
from urllib.request import Request, urlopen

URL = "http://127.0.0.1:8000/api/readings"
SAMPLES = [
    (36.3, 75, 97, 16, "NORMAL"),
    (37.8, 110, 93, 23, "WARNING"),
    (39.5, 160, 88, 32, "CRITICAL"),
    (36.3, 75, 97, 16, "NORMAL"),
    (0.0, 0, 0, 0, "SENSOR_ERROR"),
]


def main() -> None:
    print("Sending synthetic demo readings. Press Ctrl+C to stop.")
    index = 0
    while True:
        temperature, heart, oxygen, respiration, status = SAMPLES[index % len(SAMPLES)]
        payload = {
            "patient_id": "P001-DEMO",
            "temperature_c": temperature,
            "heart_rate": heart,
            "spo2_percent": oxygen,
            "respiration_bpm": respiration,
            "status": status,
        }
        request = Request(
            URL,
            data=json.dumps(payload).encode("utf-8"),
            headers={"Content-Type": "application/json"},
            method="POST",
        )
        try:
            with urlopen(request, timeout=3) as response:
                print(f"Stored {status}: {response.read().decode('utf-8')}")
        except URLError as error:
            print(f"Could not reach the API at {URL}: {error}")
            print("Start the API first with: python app.py")
            return
        index += 1
        time.sleep(5)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nDemo sender stopped.")
