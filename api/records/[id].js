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
  if (request.method !== 'PUT' && request.method !== 'DELETE') {
    response.setHeader('Allow', 'PUT, DELETE');
    sendJson(response, 405, { error: 'Method not allowed.' });
    return;
  }

  const idValue = request.query?.id;
  const id = typeof idValue === 'string' ? Number(idValue) : NaN;
  if (!Number.isSafeInteger(id) || id < 1) {
    sendJson(response, 400, { error: 'Invalid record ID.' });
    return;
  }

  try {
    const sql = getDatabase();
    await ensureSchema(sql);

    if (request.method === 'DELETE') {
      const deleted = await sql`
        DELETE FROM lost_found_records
        WHERE id = ${id}
        RETURNING id
      `;
      if (deleted.length === 0) {
        sendJson(response, 404, { error: 'Record not found.' });
        return;
      }
      sendJson(response, 200, { deleted: true });
      return;
    }

    const fields = asFields(await readForm(request));
    if (!fields) {
      sendJson(response, 400, { error: 'Invalid form data.' });
      return;
    }
    const validationError = validateRecordFields(fields, true);
    if (validationError) {
      sendJson(response, 400, { error: validationError });
      return;
    }

    const updated = await sql`
      UPDATE lost_found_records
      SET type = ${fields.type},
          item = ${fields.item},
          location = ${fields.location},
          date = ${fields.date},
          contact = ${fields.contact},
          status = ${fields.status}
      WHERE id = ${id}
      RETURNING id, type, item, location, date, contact, status
    `;
    if (updated.length === 0) {
      sendJson(response, 404, { error: 'Record not found.' });
      return;
    }
    sendJson(response, 200, updated[0]);
  } catch (error) {
    sendError(response, error);
  }
}
