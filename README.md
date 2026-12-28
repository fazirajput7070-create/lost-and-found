# University Lost and Found System

A programming-fundamentals project with a C++ console app and a website:

- A C++ menu-driven console app for the course requirements.
- A website built with HTML, CSS, and JavaScript. It uses a C++ server locally
  and on Render, or serverless Node.js functions with Neon Postgres on Vercel.

The website is an additional interface. Keep the console version for an
assignment that specifically requires a menu-driven console application.

## Features

- Add Lost and Found reports, display and search reports, update or delete
  records, and show a count summary.
- Suggest up to five possible Lost/Found pairs. The C++ backend scores item
  word overlap (60%), location word overlap (30%), and an exact date match
  (10%); it displays suggestions scoring at least 40%. This is a simple
  heuristic, not proof that two reports refer to the same item.
- Validate menu choices and required website fields.
- Load records from `lost_found_data.txt` and save changes to that file.
- Use a fixed array of `Record` structs and a two-dimensional array for the
  summary in the console version. `DATA_FILE` can override the default data
  file path for the C++ website backend.

## Run from VS Code on Linux

Open this folder in VS Code, open **Terminal → New Terminal**, and run commands
from the project folder. Install the Microsoft **C/C++** extension and make
sure GCC is installed.

### Console app

```bash
g++ -std=c++17 -Wall -Wextra -pedantic main.cpp record_store.cpp -o lost_found
./lost_found
```

### Website with the C++ backend

Set a local demo password (at least 16 printable ASCII characters) before
starting the server:

```bash
export LOST_FOUND_PASSWORD='use-a-long-local-demo-password'
g++ -std=c++17 -Wall -Wextra -pedantic web_server.cpp record_store.cpp -o lost_found_server
./lost_found_server
```

Then open `http://127.0.0.1:8080` in a browser. Keep the terminal open while
using the site, sign in with that password, and press **Ctrl+C** to stop the
server. It listens only on this computer by default.

The website uses one shared demo password for all report and match API
requests. Share it only with people allowed to view contact details and
manage reports. The password is not stored in the repository; the browser
keeps it in memory only until you reload or sign out. Hosted sites use HTTPS
at their public edge. Do not expose the local HTTP server directly to the
internet.

### Prepare a Vercel deployment

The Vercel version serves the website from `web/`, runs the API from `api/`,
and stores records in Neon Postgres. Its database table is created
automatically on the first API request. It does not use the C++ file backend.

1. Push the project to a **private** GitHub repository. Do not upload
   `lost_found_data.txt`, `.env`, passwords, or real contact details.
2. In Vercel, import the repository and keep the project root at the repository
   root. `vercel.json` configures `web/` as the static output directory.
3. Create a Neon Postgres database and add its connection string as the
   `DATABASE_URL` environment variable in Vercel.
4. Add `LOST_FOUND_PASSWORD` as a Vercel secret. Use a unique password of at
   least 16 printable ASCII characters; do not reuse your GitHub password.
5. Deploy, wait for the deployment to finish, then share the Vercel URL and
   demo password through separate channels.

Review the current Vercel and Neon plans before provisioning resources. The
site uses one shared password, not individual accounts or role permissions.
This educational sample is not intended for sensitive or official university
records. Use invented contact details for a public demo.

### Prepare a Render deployment

`Dockerfile` and `render.yaml` describe a Render web service. The service uses
a persistent disk for the records file and asks you to provide
`LOST_FOUND_PASSWORD` as a secret during setup. Render's persistent disk
requires a paid service plan. The data file `.gitignore` entry prevents local
records from being added to Git by accident.

1. Make a **private** GitHub repository and upload the project files. Do not
   upload `lost_found_data.txt`, `.env`, passwords, or real contact details.
2. In Render, create a new **Blueprint** from that private repository and
   review the plan and disk charges before confirming.
3. Set `LOST_FOUND_PASSWORD` when prompted to a unique password of at least
   16 printable ASCII characters. Do not reuse your GitHub password.
4. Wait for the deployment health check to pass, then share the Render URL
   and the demo password with your friend through separate channels.

The live site has one shared password, not individual accounts or role
permissions. This educational sample is not intended for sensitive or
official university records. Use invented contact details in a public demo.

## Run with MinGW on Windows

```powershell
g++ -std=c++17 -Wall -Wextra -pedantic main.cpp record_store.cpp -o lost_found.exe
.\lost_found.exe
```

For the website server, link Windows sockets:

```powershell
$env:LOST_FOUND_PASSWORD = "use-a-long-local-demo-password"
g++ -std=c++17 -Wall -Wextra -pedantic web_server.cpp record_store.cpp -lws2_32 -o lost_found_server.exe
.\lost_found_server.exe
```

Open `http://127.0.0.1:8080` while the server is running.

## Project structure

- `main.cpp` — course-style console menu and operations.
- `record_store.h` / `record_store.cpp` — shared record format and file
  loading/saving.
- `web_server.cpp` — local C++ HTTP server and record API.
- `web/index.html` — website content and forms.
- `web/styles.css` — responsive visual styling.
- `web/app.js` — browser search, filters, forms, and API requests.
- `project_flowchart.mmd` — editable whole-project flowchart source.

Both programs use `lost_found_data.txt` in the folder from which they are
started unless `DATA_FILE` is set. Do not run the console app and website
server against the same file at the same time: each process reads and writes
the whole file, so simultaneous changes could overwrite one another. Contact
details entered on the demo website are stored in the data file and shown on
the report cards; use sample details for demonstrations.
