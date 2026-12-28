const reportList = document.querySelector('#report-list');
const notice = document.querySelector('#notice');
const createForm = document.querySelector('#create-form');
const editDialog = document.querySelector('#edit-dialog');
const editForm = document.querySelector('#edit-form');
const authDialog = document.querySelector('#auth-dialog');
const authForm = document.querySelector('#auth-form');
const logoutButton = document.querySelector('#logout-button');
const records = [];
let authToken = '';

function showNotice(message) {
  notice.textContent = message;
  notice.hidden = !message;
}

async function request(path, options = {}) {
  const headers = new Headers(options.headers || {});
  if (authToken) {
    headers.set('Authorization', `Basic ${authToken}`);
  }
  const response = await fetch(path, { ...options, headers });
  const result = await response.json();
  if (response.status === 401) {
    authToken = '';
    logoutButton.hidden = true;
    if (!authDialog.open) {
      authDialog.showModal();
    }
    throw new Error('Sign in to access the reports.');
  }
  if (!response.ok) {
    throw new Error(result.error || 'The request could not be completed.');
  }
  return result;
}

function formValues(form) {
  return new URLSearchParams(new FormData(form)).toString();
}

function createTextElement(tag, className, text) {
  const element = document.createElement(tag);
  if (className) {
    element.className = className;
  }
  element.textContent = text;
  return element;
}

function updateSummary() {
  document.querySelector('#open-count').textContent =
    records.filter((record) => record.status === 'Open').length;
  document.querySelector('#lost-count').textContent =
    records.filter((record) => record.type === 'Lost').length;
  document.querySelector('#found-count').textContent =
    records.filter((record) => record.type === 'Found').length;
}

function renderMatches(matches) {
  const matchList = document.querySelector('#match-list');
  matchList.replaceChildren();
  if (matches.length === 0) {
    matchList.append(
      createTextElement(
        'p',
        'empty-match',
        'No possible matches yet. Suggestions appear when open Lost and Found reports share enough details.',
      ),
    );
    return;
  }

  matches.forEach((match) => {
    const card = document.createElement('article');
    card.className = 'match-card';

    function reportSummary(record, type) {
      const summary = document.createElement('div');
      summary.className = 'match-report';
      summary.append(
        createTextElement(
          'span',
          `badge ${type === 'Lost' ? 'badge-lost' : 'badge-found'}`,
          `${type} #${record.id}`,
        ),
        createTextElement('h3', '', record.item),
        createTextElement('p', 'match-location', `⌖  ${record.location}`),
        createTextElement('p', '', `Date: ${record.date}`),
      );
      return summary;
    }

    const score = document.createElement('div');
    score.className = 'match-score';
    const percentage = document.createElement('strong');
    percentage.textContent = `${match.percentage}%`;
    const label = createTextElement('span', '', 'possible match');
    const meter = document.createElement('div');
    meter.className = 'match-meter';
    meter.setAttribute('role', 'progressbar');
    meter.setAttribute('aria-label', 'Possible match score');
    meter.setAttribute('aria-valuemin', '0');
    meter.setAttribute('aria-valuemax', '100');
    meter.setAttribute('aria-valuenow', String(match.percentage));
    const fill = document.createElement('span');
    fill.style.width = `${match.percentage}%`;
    meter.append(fill);
    score.append(percentage, label, meter);

    card.append(
      reportSummary(match.lost, 'Lost'),
      score,
      reportSummary(match.found, 'Found'),
    );
    matchList.append(card);
  });
}

function createReportCard(record) {
  const card = document.createElement('article');
  card.className = 'report-card';

  const topline = document.createElement('div');
  topline.className = 'card-topline';
  topline.append(
    createTextElement(
      'span',
      `badge ${record.type === 'Lost' ? 'badge-lost' : 'badge-found'}`,
      record.type,
    ),
    createTextElement('span', 'record-number', `#${record.id}`),
  );

  const title = createTextElement('h3', '', record.item);
  const location = createTextElement('p', 'card-location', `⌖  ${record.location}`);
  const date = createTextElement('p', 'card-date', `Reported ${record.date}`);

  const footer = document.createElement('div');
  footer.className = 'card-footer';
  footer.append(
    createTextElement('span', 'card-contact', record.contact),
    createTextElement(
      'span',
      `badge ${record.status === 'Resolved' ? 'badge-resolved' : 'badge-found'}`,
      record.status,
    ),
  );

  const actions = document.createElement('div');
  actions.className = 'card-actions';
  const editButton = createTextElement('button', 'text-button', 'Edit');
  editButton.type = 'button';
  editButton.addEventListener('click', () => openEditDialog(record));
  const deleteButton = createTextElement('button', 'delete-button', 'Delete');
  deleteButton.type = 'button';
  deleteButton.addEventListener('click', () => deleteRecord(record.id));
  actions.append(editButton, deleteButton);

  card.append(topline, title, location, date, footer, actions);
  return card;
}

function renderRecords() {
  const query = document.querySelector('#search-input').value.trim().toLowerCase();
  const type = document.querySelector('#type-filter').value;
  const status = document.querySelector('#status-filter').value;
  const filtered = records.filter((record) => {
    const matchesText =
      record.item.toLowerCase().includes(query) ||
      record.location.toLowerCase().includes(query);
    return (
      matchesText &&
      (type === 'All' || record.type === type) &&
      (status === 'All' || record.status === status)
    );
  });

  document.querySelector('#result-count').textContent =
    `${filtered.length} ${filtered.length === 1 ? 'report' : 'reports'}`;
  reportList.replaceChildren();
  if (filtered.length === 0) {
    reportList.append(
      createTextElement(
        'p',
        'empty-state',
        records.length === 0
          ? 'No reports yet. Add the first one below.'
          : 'No reports match your search. Try another keyword or filter.',
      ),
    );
    return;
  }

  filtered.forEach((record) => reportList.append(createReportCard(record)));
}

async function loadRecords() {
  showNotice('');
  try {
    const loaded = await request('/api/records');
    const matches = await request('/api/matches');
    records.splice(0, records.length, ...loaded);
    updateSummary();
    renderRecords();
    renderMatches(matches);
  } catch (error) {
    if (authDialog.open) {
      return;
    }
    showNotice(`${error.message} Check the server and database configuration.`);
    document.querySelector('#result-count').textContent = 'Could not load reports';
  }
}

async function deleteRecord(id) {
  if (!window.confirm(`Delete report #${id}?`)) {
    return;
  }
  try {
    await request(`/api/records/${id}`, { method: 'DELETE' });
    await loadRecords();
  } catch (error) {
    showNotice(error.message);
  }
}

function openEditDialog(record) {
  for (const [name, value] of Object.entries(record)) {
    const field = editForm.elements.namedItem(name);
    if (field) {
      field.value = value;
    }
  }
  document.querySelector('#edit-message').textContent = '';
  document.querySelector('#edit-message').classList.remove('error');
  editDialog.showModal();
}

createForm.addEventListener('submit', async (event) => {
  event.preventDefault();
  const message = document.querySelector('#form-message');
  message.textContent = '';
  message.classList.remove('error');

  try {
    await request('/api/records', {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body: formValues(createForm),
    });
    createForm.reset();
    message.textContent = 'Report published.';
    await loadRecords();
  } catch (error) {
    message.textContent = error.message;
    message.classList.add('error');
  }
});

editForm.addEventListener('submit', async (event) => {
  event.preventDefault();
  const message = document.querySelector('#edit-message');
  message.textContent = '';
  message.classList.remove('error');
  const id = editForm.elements.namedItem('id').value;
  const data = formValues(editForm);

  try {
    await request(`/api/records/${id}`, {
      method: 'PUT',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body: data,
    });
    editDialog.close();
    await loadRecords();
  } catch (error) {
    message.textContent = error.message;
    message.classList.add('error');
  }
});

document.querySelector('#close-dialog').addEventListener('click', () => {
  editDialog.close();
});
document.querySelector('#cancel-edit').addEventListener('click', () => {
  editDialog.close();
});
document.querySelector('#search-input').addEventListener('input', renderRecords);
document.querySelector('#type-filter').addEventListener('change', renderRecords);
document.querySelector('#status-filter').addEventListener('change', renderRecords);

authForm.addEventListener('submit', async (event) => {
  event.preventDefault();
  const message = document.querySelector('#auth-message');
  message.textContent = '';
  message.classList.remove('error');
  const password = new FormData(authForm).get('password');
  authToken = btoa(`owner:${password}`);

  try {
    await request('/api/records');
    authDialog.close();
    authForm.reset();
    logoutButton.hidden = false;
    await loadRecords();
  } catch (error) {
    message.textContent =
      error.message === 'Sign in to access the reports.'
        ? 'That password was not accepted.'
        : error.message;
    message.classList.add('error');
    authToken = '';
  }
});

logoutButton.addEventListener('click', () => {
  authToken = '';
  records.length = 0;
  updateSummary();
  renderRecords();
  renderMatches([]);
  logoutButton.hidden = true;
  authDialog.showModal();
});

loadRecords();
