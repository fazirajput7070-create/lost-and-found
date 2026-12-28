import { timingSafeEqual } from 'node:crypto';
import { neon } from '@neondatabase/serverless';

let database;
let schemaReady;

export function sendJson(response, status, value) {
  response.statusCode = status;
  response.setHeader('Content-Type', 'application/json; charset=utf-8');
  response.setHeader('Cache-Control', 'no-store');
  response.setHeader('X-Content-Type-Options', 'nosniff');
  response.end(JSON.stringify(value));
}

export function isAuthorized(request) {
  const password = process.env.LOST_FOUND_PASSWORD;
  if (
    typeof password !== 'string' ||
    password.length < 16 ||
    password.length > 128 ||
    !/^[\x21-\x7e]+$/.test(password)
  ) {
    return null;
  }

  const expected = Buffer.from(
    `Basic ${Buffer.from(`owner:${password}`).toString('base64')}`,
  );
  const supplied = Buffer.from(request.headers.authorization || '');
  return (
    supplied.length === expected.length &&
    timingSafeEqual(supplied, expected)
  );
}

export function authorize(request, response) {
  const authorized = isAuthorized(request);
  if (authorized === null) {
    sendJson(response, 503, {
      error: 'Server authentication is not configured.',
    });
    return false;
  }
  if (!authorized) {
    sendJson(response, 401, {
      error: 'Sign in to access the reports.',
    });
    return false;
  }
  return true;
}

export function getDatabase() {
  if (!process.env.DATABASE_URL) {
    throw Object.assign(new Error('The database is not configured.'), {
      statusCode: 503,
    });
  }
  database ??= neon(process.env.DATABASE_URL);
  return database;
}

export async function ensureSchema(sql) {
  if (!schemaReady) {
    schemaReady = sql`
      CREATE TABLE IF NOT EXISTS lost_found_records (
        id INTEGER GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
        type TEXT NOT NULL,
        item TEXT NOT NULL,
        location TEXT NOT NULL,
        date TEXT NOT NULL,
        contact TEXT NOT NULL,
        status TEXT NOT NULL
      )
    `;
  }
  try {
    await schemaReady;
  } catch (error) {
    schemaReady = undefined;
    throw error;
  }
}

export async function readForm(request) {
  let body = request.body;
  if (body === undefined) {
    const chunks = [];
    for await (const chunk of request) {
      chunks.push(Buffer.isBuffer(chunk) ? chunk : Buffer.from(chunk));
      if (Buffer.concat(chunks).length > 32768) {
        return null;
      }
    }
    body = Buffer.concat(chunks).toString('utf8');
  }

  if (typeof body === 'string' || Buffer.isBuffer(body)) {
    return new URLSearchParams(body.toString());
  }
  if (body instanceof URLSearchParams) {
    return body;
  }
  if (!body || typeof body !== 'object' || Array.isArray(body)) {
    return null;
  }

  const fields = new URLSearchParams();
  for (const [key, value] of Object.entries(body)) {
    if (typeof value !== 'string') {
      return null;
    }
    fields.append(key, value);
  }
  return fields;
}

export function asFields(form) {
  if (!form) {
    return null;
  }
  const fields = Object.create(null);
  for (const [key, value] of form.entries()) {
    if (Object.hasOwn(fields, key)) {
      return null;
    }
    fields[key] = value;
  }
  return fields;
}

export function sendError(response, error) {
  console.error('Lost and Found API request failed:', error);
  sendJson(response, error.statusCode || 500, {
    error:
      error.statusCode === 503
        ? error.message
        : 'The request could not be completed.',
  });
}
