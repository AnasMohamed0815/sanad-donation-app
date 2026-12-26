# Sanad (سند) - Charity Donation Management System

A native **Windows desktop application** (C++ / Win32 / GDI+) that connects people who have extra or unused items with people who need them.
Donors publish items (food, clothes, books, furniture, blankets, home appliances); beneficiaries request a quantity; administrators review everything.
The backend is **Supabase** (PostgreSQL, Auth, Storage, Row Level Security) - there is no custom server.

> Arabic / English / French with full RTL support - light and dark themes - one portable `.exe`.

<!-- Add screenshots: put images in docs/screenshots and link them here -->
<!-- ![Dashboard](docs/screenshots/dashboard.png) -->

## Features
- **Accounts:** register, login, "remember me" (encrypted with Windows DPAPI), forgot password with an e-mailed code, blocked accounts.
- **Home dashboard:** live statistics, quick actions, latest donations, pull-to-refresh and auto-refresh.
- **Donations:** search / filter / sort / paginate, details page with image, share (WhatsApp, Telegram, e-mail, copy), report.
- **Add donation:** validated form with image upload; every new donation needs **admin approval** before it is published.
- **Requests:** choose a quantity; stock is reserved immediately and returned if the request is cancelled or rejected.
- **My activity, notifications, profile, settings** (language, light / dark / system theme, notification preferences).
- **Admin dashboard:** statistics, approve / reject / delete donations, accept / reject requests, block users, charts, CSV export.

## Tech
| | |
|---|---|
| Language | C++17 |
| UI | Win32 API + GDI+ (custom drawn, double buffered, DPI aware, RTL mirroring) |
| Networking | WinHTTP (HTTPS only), small custom JSON parser |
| Backend | Supabase: PostgreSQL, Auth, Storage, RLS, SQL functions / triggers |
| Security | RLS on every table, server-side functions for bookings and admin actions, row locking, DPAPI for saved logins |

## Getting started
### 1. Supabase
1. Create a free project at <https://supabase.com>.
2. In **SQL Editor** run the scripts in `database/` **in this order**:
   `sanad_00_base_schema.sql` -> `sanad_pages_8_11.sql` -> `sanad_signup_trigger.sql` -> `sanad_02_pages_5_6_7.sql` -> `sanad_03_quantity_and_status.sql` -> `sanad_04_admin_approval.sql` -> `sanad_05_admin_notifications.sql`
   (optional: `sanad_01_seed_demo_data.sql` after you registered a user).
3. Make yourself admin: `update public.profiles set role = 'admin' where email = 'you@example.com';`
4. *(Forgot password)* Authentication -> SMTP: configure a custom SMTP server and put `{{ .Token }}` in the **Reset Password** e-mail template.

### 2. Build
1. Open the solution in **Visual Studio 2022**, configuration **Release | x64**.
2. Copy `Project4/Secrets.example.h` to `Project4/Secrets.h` and fill in your Supabase **Project URL** and **anon (public) key**.
   **Never** use the `service_role` key in the app.
3. Put your logo at `Project4/assets/logo.png` (run `Project4/Make-Icon-From-Logo.ps1` to build the exe icon `assets/app.ico`).
4. Build **Release | x64** (the Release configuration already uses the static runtime `/MT`, so the `.exe` runs on any Windows 10/11 PC without extra installs).

## Project layout
- `Project4/` - the Visual Studio project (all sources). `database/` - SQL scripts.
- `Main.cpp` - window, page manager, navigation history, full screen, theme.
- `PageBase.*` - shared UI toolkit (painting, scrolling, buttons, tables, native controls that scroll).
- `*Page.cpp` - one file per screen. `Auth.*`, `Rest.*`, `Http.*` - networking. `Loc.h` - all texts (EN / AR / FR).
- `Project4/assets/` - logo and icon (embedded into the exe by `Sanad.rc`).

## Roadmap
Donor-side request acceptance, map / GPS, mobile app, push notifications, donor ratings, automatic hiding of expired food.

## License
MIT - see `LICENSE`.
