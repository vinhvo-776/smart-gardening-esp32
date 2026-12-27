const SHEET_NAME = "DATA 1"; 

function doPost(e) {
  try {
    const sheet = SpreadsheetApp.getActiveSpreadsheet().getSheets()[0];
    const data = JSON.parse(e.postData.contents);

    sheet.appendRow([
      new Date(),
      data.mode ?? "",
      data.timeValid ?? "",
      data.sensorError ?? "",
      data.temp ?? "",
      data.hum ?? "",
      data.soil ?? "",
      data.lux ?? "",
      data.pump ?? "",
      data.fan ?? "",
      data.grow ?? "",
      data.hal ?? ""
    ]);

    return ContentService
      .createTextOutput(JSON.stringify({ status: "ok" }))
      .setMimeType(ContentService.MimeType.JSON);
  } catch (err) {
    return ContentService
      .createTextOutput(JSON.stringify({ status: "error", message: err.message }))
      .setMimeType(ContentService.MimeType.JSON);
  }
}

function doGet(e) {
  try {
    const sheet = SpreadsheetApp.getActiveSpreadsheet().getSheets()[0];
    const lastRow = sheet.getLastRow();
    const lastCol = sheet.getLastColumn();

    if (lastRow < 1) {
      return ContentService
        .createTextOutput(JSON.stringify({ status: "ok", rows: [] }))
        .setMimeType(ContentService.MimeType.JSON);
    }

    const limit = Math.min(Number(e?.parameter?.limit) || 20, 200);
    const headers = sheet.getRange(1, 1, 1, lastCol).getValues()[0];
    const startRow = Math.max(2, lastRow - limit + 1);

    const rows = [];
    if (lastRow >= 2) {
      const values = sheet.getRange(startRow, 1, lastRow - startRow + 1, lastCol).getValues();
      for (const r of values) {
        const obj = {};
        headers.forEach((h, idx) => {
          obj[h || `col_${idx + 1}`] = r[idx];
        });
        rows.push(obj);
      }
    }

    return ContentService
      .createTextOutput(JSON.stringify({
        status: "ok",
        totalRows: Math.max(0, lastRow - 1),
        returned: rows.length,
        rows
      }))
      .setMimeType(ContentService.MimeType.JSON);
  } catch (err) {
    return ContentService
      .createTextOutput(JSON.stringify({ status: "error", message: err.message }))
      .setMimeType(ContentService.MimeType.JSON);
  }
}