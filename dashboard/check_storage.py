"""Check storage of demo statuses using a temporary database."""
from pathlib import Path
from tempfile import TemporaryDirectory

import app


def main() -> None:
    with TemporaryDirectory() as folder:
        app.DATA_DIR = Path(folder)
        app.DB_PATH = app.DATA_DIR / 'check.db'
        app.initialize_db()
        statuses = ['NORMAL', 'WARNING', 'CRITICAL', 'SENSOR_ERROR']
        for status in statuses:
            app.add_reading(app.ReadingIn(temperature_c=36.5, heart_rate=75,
                            spo2_percent=98, respiration_bpm=16, status=status))
        stored = [row['status'] for row in app.list_readings(limit=4)]
        if stored != statuses[::-1]:
            raise RuntimeError(f'Unexpected stored statuses: {stored}')
        settings = app.DashboardSettings(refresh_seconds=3, history_limit=250,
                                        chart_metric="spo2_percent", sound_enabled=True)
        app.save_settings(settings)
        if app.get_settings() != settings:
            raise RuntimeError("Settings were not persisted")
        if len(app.list_readings(limit=2)) != 2:
            raise RuntimeError("Reading limit was not respected")
        print('Storage OK:', ', '.join(stored))
        print('Settings persistence and reading limit OK')


if __name__ == '__main__':
    main()
