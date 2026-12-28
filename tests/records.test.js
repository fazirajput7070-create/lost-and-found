import test from 'node:test';
import assert from 'node:assert/strict';
import {
  findTopMatches,
  validateRecordFields,
} from '../lib/records.js';
import { isAuthorized } from '../lib/server.js';

test('record field validation enforces storage-compatible values', () => {
  const valid = {
    type: 'Lost',
    item: 'Blue backpack',
    location: 'Library',
    date: '2026-12-28',
    contact: 'friend@example.test',
  };
  assert.equal(validateRecordFields(valid), null);
  assert.match(validateRecordFields({ ...valid, item: 'x'.repeat(161) }), /item/);
  assert.match(validateRecordFields({ ...valid, contact: 'bad|contact' }), /contact/);
  assert.match(validateRecordFields({ ...valid, type: 'Other' }), /Type must/);
  assert.match(
    validateRecordFields({ ...valid, status: 'Closed' }, true),
    /status/,
  );
});

test('match suggestions filter closed reports and rank the best five', () => {
  const lost = {
    id: 1,
    type: 'Lost',
    item: 'Blue backpack',
    location: 'Main Library',
    date: '2026-12-28',
    contact: 'lost@example.test',
    status: 'Open',
  };
  const found = {
    id: 2,
    type: 'Found',
    item: 'Blue backpack',
    location: 'Main Library',
    date: '2026-12-28',
    contact: 'found@example.test',
    status: 'Open',
  };
  const matches = findTopMatches([
    lost,
    found,
    { ...found, id: 3, status: 'Resolved' },
  ]);
  assert.deepEqual(matches, [{ percentage: 100, lost, found }]);
  assert.deepEqual(findTopMatches([lost, { ...found, id: 4 }], 0), []);
});

test('API authentication accepts only the configured shared password', (context) => {
  const previousPassword = process.env.LOST_FOUND_PASSWORD;
  context.after(() => {
    if (previousPassword === undefined) {
      delete process.env.LOST_FOUND_PASSWORD;
    } else {
      process.env.LOST_FOUND_PASSWORD = previousPassword;
    }
  });
  process.env.LOST_FOUND_PASSWORD = 'a-long-demo-password';
  const authorization =
    `Basic ${Buffer.from('owner:a-long-demo-password').toString('base64')}`;

  assert.equal(isAuthorized({ headers: { authorization } }), true);
  assert.equal(
    isAuthorized({ headers: { authorization: 'Basic invalid' } }),
    false,
  );
  assert.equal(isAuthorized({ headers: {} }), false);
});
