export const MAX_RECORDS = 200;

export function validField(value, maximumLength) {
  return (
    typeof value === 'string' &&
    value.length > 0 &&
    Buffer.byteLength(value, 'utf8') <= maximumLength &&
    !value.includes('|') &&
    !/[\u0000-\u001f\u007f]/u.test(value)
  );
}

export function validateRecordFields(fields, includeStatus = false) {
  const required = ['type', 'item', 'location', 'date', 'contact'];
  if (includeStatus) {
    required.push('status');
  }

  for (const key of required) {
    const maximumLength =
      key === 'item' ? 160 :
      key === 'location' || key === 'contact' ? 120 :
      key === 'date' ? 40 : 16;
    if (!validField(fields[key], maximumLength)) {
      return `Invalid or missing field: ${key}`;
    }
  }
  if (fields.type !== 'Lost' && fields.type !== 'Found') {
    return includeStatus
      ? 'Invalid type or status.'
      : 'Type must be Lost or Found.';
  }
  if (includeStatus && fields.status !== 'Open' && fields.status !== 'Resolved') {
    return 'Invalid type or status.';
  }
  return null;
}

function tokenize(text) {
  return [
    ...new Set(
      text
        .toLowerCase()
        .replace(/[^a-z0-9]+/g, ' ')
        .trim()
        .split(/\s+/)
        .filter(Boolean),
    ),
  ];
}

function wordSimilarity(first, second) {
  const firstWords = tokenize(first);
  const secondWords = tokenize(second);
  if (firstWords.length === 0 || secondWords.length === 0) {
    return 0;
  }
  const secondSet = new Set(secondWords);
  const common = firstWords.filter((word) => secondSet.has(word)).length;
  return common / (firstWords.length + secondWords.length - common);
}

function matchScore(lost, found) {
  const itemScore = wordSimilarity(lost.item, found.item);
  const locationScore = wordSimilarity(lost.location, found.location);
  const dateScore = lost.date !== '' && lost.date === found.date ? 1 : 0;
  return Math.floor(itemScore * 60 + locationScore * 30 + dateScore * 10 + 0.5);
}

export function findTopMatches(records, capacity = 5, minimumScore = 40) {
  const matches = [];
  for (const lost of records) {
    if (lost.type !== 'Lost' || lost.status !== 'Open') {
      continue;
    }
    for (const found of records) {
      if (found.type !== 'Found' || found.status !== 'Open') {
        continue;
      }
      const percentage = matchScore(lost, found);
      if (percentage < minimumScore) {
        continue;
      }
      let position = 0;
      while (
        position < matches.length &&
        matches[position].percentage >= percentage
      ) {
        position += 1;
      }
      if (position < capacity) {
        matches.splice(position, 0, { percentage, lost, found });
        if (matches.length > capacity) {
          matches.pop();
        }
      }
    }
  }
  return matches;
}
