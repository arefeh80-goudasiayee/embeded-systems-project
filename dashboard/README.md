# داشبورد نبض‌بان

داشبورد محلی این پروژه با FastAPI و SQLite پیاده‌سازی شده و رابط فارسی آن در `static/index.html` قرار دارد.

## پیش‌نیاز و اجرا

Python 3.10 یا جدیدتر لازم است. در همین پوشه اجرا کنید:

```powershell
py -m venv .venv
.\.venv\Scripts\Activate.ps1
python -m pip install -r requirements.txt
python demo_mode.py
```

سپس `http://127.0.0.1:8000/` را باز کنید. برای دیدن مستندات تعاملی API به `/docs` بروید.

برای اجرای API بدون تولید دادهٔ خودکار، `python app.py` را اجرا کنید. در پنجرهٔ جداگانه می‌توانید `python demo_sender.py` را برای ارسال نمونه‌های ساختگی اجرا کنید.

## APIهای اصلی

- `GET /health` بررسی در دسترس بودن سرویس
- `GET /api/latest` دریافت آخرین نمونه
- `GET /api/readings?limit=100` دریافت سوابق
- `POST /api/readings` ثبت نمونهٔ جدید
- `GET /api/settings` و `PUT /api/settings` دریافت و ذخیرهٔ تنظیمات داشبورد
- `DELETE /api/readings` پاک‌کردن سوابق محلی

## ذخیره‌سازی

SQLite به‌صورت خودکار در `data/vitals.db` ساخته می‌شود. این فایل محلی است و در Git ثبت نمی‌شود.

## اتصال Wokwi

برای اتصال شبیه‌سازی به داشبورد، راهنمای [`dashboard-local-bridge-guide.md`](dashboard-local-bridge-guide.md) را دنبال کنید. برای جزئیات معماری و محدودیت‌ها به README اصلی مخزن مراجعه کنید.

این نرم‌افزار نمایشی و آموزشی است و برای تصمیم‌گیری پزشکی یا ذخیرهٔ اطلاعات واقعی بیماران طراحی نشده است.
