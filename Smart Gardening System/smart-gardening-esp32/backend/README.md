# Google Apps Script Backend

Google Apps Script web app for receiving telemetry from the ESP32 and reading recent rows from Google Sheets.

## Endpoints
- **`doPost(e)`**: Parses the JSON payload and appends a row with a server timestamp (`new Date()`), followed by `mode`, `timeValid`, `sensorError`, `temp`, `hum`, `soil`, `lux`, `pump`, `fan`, `grow`, and `hal` (12 values total including the timestamp). Returns `{ "status": "ok" }` or `{ "status": "error", "message": "..." }`.
- **`doGet(e)`**: Reads row 1 as headers and returns up to `limit` most recent rows (default `20`, max `200`) as JSON (`status`, `totalRows`, `returned`, `rows`).

## Sheet Notes
- `SHEET_NAME` is declared as `"DATA 1"`, though the current script uses `SpreadsheetApp.getActiveSpreadsheet().getSheets()[0]` (the first sheet in the spreadsheet) rather than looking up by name.
- Although the firmware specification mentions 14 JSON telemetry fields, this `Code.gs` version only logs the fields listed above (`pendingMode`, `testRunning`, and `alarmAcked` are not appended).

## Deployment
1. Open the target Google Sheet and go to **Extensions > Apps Script**.
2. Paste `Code.gs` and save.
3. Click **Deploy > New deployment**, select **Web app**, set access as needed, and copy the `/exec` URL into your local ESP32 configuration.
4. Expected telemetry cadence from the firmware is **120 seconds** (`TELEMETRY_MS = 120000UL`).