import {
  asFields,
  authorize,
  ensureSchema,
  getDatabase,
  readForm,
  sendError,
  sendJson,
} from '../../lib/server.js';
import { validateRecordFields } from '../../lib/records.js';

export default async function handler(request, response) {
  if (!authorize(request, response)) {
    return;
  }
  if (request.method !== 'GET' && request.method !== 'POST') {
    response.setHeader('Allow', 'GET, POST');
    sendJson(response, 405, { error: 'Method not allowed.' });
    return;
  }

  try {
    const sql = getDatabase();
    await ensureSchema(sql);

    if (request.method === 'GET') {
      const records = await sql`
        SELECT id, type, item, location, date, contact, status
        FROM lost_found_records
        ORDER BY id
      `;
      sendJson(response, 200, records);
      return;
    }

    const fields = asFields(await readForm(request));
    if (!fields) {
      sendJson(response, 400, { error: 'Invalid form data.' });
      return;
    }
    const validationError = validateRecordFields(fields);
    if (validationError) {
      sendJson(response, 400, { error: validationError });
      return;
    }

    const [, inserted] = await sql.transaction([
      sql`LOCK TABLE lost_found_records IN EXCLUSIVE MODE`,
      sql`
        INSERT INTO lost_found_records
          (type, item, location, date, contact, status)
        SELECT ${fields.type}, ${fields.item}, ${fields.location}, ${fields.date},
               ${fields.contact}, 'Open'
        WHERE (SELECT COUNT(*) FROM lost_found_records) < 200
        RETURNING id, type, item, location, date, contact, status
      `,
    ]);
    if (inserted.length === 0) {
      sendJson(response, 409, { error: 'The record list is full.' });
      return;
    }
    sendJson(response, 201, inserted[0]);
  } catch (error) {
    sendError(response, error);
  }
}
