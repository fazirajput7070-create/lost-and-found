import { findTopMatches } from '../lib/records.js';
import {
  authorize,
  ensureSchema,
  getDatabase,
  sendError,
  sendJson,
} from '../lib/server.js';

export default async function handler(request, response) {
  if (!authorize(request, response)) {
    return;
  }
  if (request.method !== 'GET') {
    response.setHeader('Allow', 'GET');
    sendJson(response, 405, { error: 'Method not allowed.' });
    return;
  }

  try {
    const sql = getDatabase();
    await ensureSchema(sql);
    const records = await sql`
      SELECT id, type, item, location, date, contact, status
      FROM lost_found_records
      ORDER BY id
    `;
    sendJson(response, 200, findTopMatches(records));
  } catch (error) {
    sendError(response, error);
  }
}
