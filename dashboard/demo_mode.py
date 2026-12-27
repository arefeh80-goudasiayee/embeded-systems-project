"""Run the API and a synthetic-reading feed in one local process."""

import threading
import time

import uvicorn

from app import ReadingIn, add_reading, app, initialize_db

SAMPLES = [
    (36.3, 75, 97, 16, "NORMAL"),
    (37.8, 110, 93, 23, "WARNING"),
    (39.5, 160, 88, 32, "CRITICAL"),
    (36.4, 78, 98, 17, "NORMAL"),
    (0.0, 0, 0, 0, "SENSOR_ERROR"),
]


def send_demo_data() -> None:
    index = 0
    while True:
        temperature, heart, oxygen, respiration, status = SAMPLES[index % len(SAMPLES)]
        add_reading(
            ReadingIn(
                patient_id="P001-DEMO",
                temperature_c=temperature,
                heart_rate=heart,
                spo2_percent=oxygen,
                respiration_bpm=respiration,
                status=status,
            )
        )
        print(f"Stored synthetic {status} sample")
        index += 1
        time.sleep(5)


if __name__ == "__main__":
    initialize_db()
    threading.Thread(target=send_demo_data, daemon=True).start()
    print("Dashboard: http://127.0.0.1:8000  |  API docs: http://127.0.0.1:8000/docs")
    print("Press Ctrl+C to stop the local demo.")
    uvicorn.run(app, host="127.0.0.1", port=8000)
