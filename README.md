# Sanad (سند) – Charity Donation Management System

**Sanad** is a native Windows desktop application developed using **C++17** and **Win32 API**. It aims to connect people who have unused or extra items with people who need them, making charitable donations easier, more organized, and accessible.

Donors can publish available items, beneficiaries can request the quantities they need, and administrators can manage donations and requests through a centralized dashboard.

The application uses **Supabase** as its backend, providing PostgreSQL database services, authentication, file storage, and Row Level Security (RLS). No custom backend server is required.

- **Platform:** Windows 10 / 11
- **Languages:** Arabic, English, and French
- **Interface:** Full RTL support
- **Themes:** Light, Dark, and System
- **Application:** Portable Windows executable (.exe)

---

## Application Tour

![Sanad Application Tour](docs/screenshots/Sanad_app_tour.png)

## Application Screenshots

### 1. Home Dashboard
![Home Dashboard](docs/screenshots/1_Home.png)

### 2. Find Donations
![Find Donations](docs/screenshots/2_Find_Donations.png)

### 3. My Activity
![My Activity](docs/screenshots/3_My_Activity.png)

### 4. Notifications
![Notifications](docs/screenshots/4_Notifications.png)

### 5. User Profile
![User Profile](docs/screenshots/5_Profile.png)

### 6. Settings
![Settings](docs/screenshots/7_Settings.png)

### 7. Admin Dashboard
![Admin Dashboard](docs/screenshots/8_Admin_Dashboard.png)

---

## System Architecture

The application follows a client-backend architecture, with the Windows desktop application communicating directly with Supabase services over HTTPS.

![Sanad System Architecture](docs/screenshots/Sanad_architecture.png)

**Main components:**
- **Desktop Client:** C++17 application built with Win32 API and GDI+.
- **Database:** Supabase PostgreSQL.
- **Authentication:** Supabase Auth.
- **File Storage:** Supabase Storage.
- **Access Control:** PostgreSQL Row Level Security (RLS).
- **Backend Logic:** SQL functions, triggers, and database-level operations.

---

## Features

### 1. User Accounts & Authentication
- User registration and login.
- Remember Me functionality with Windows DPAPI encryption.
- Forgot password using an emailed verification code.
- Blocked account handling.
- Secure communication over HTTPS.

### 2. Home Dashboard
- Live statistics.
- Quick access to common actions.
- Latest donations.
- Pull-to-refresh and automatic refresh.

### 3. Donation Management
- Browse available donations.
- Search, filter, sort, and paginate donation listings.
- Detailed donation information with images.
- Share donations through WhatsApp, Telegram, and email, or copy their links.
- Report inappropriate donations.

### 4. Add Donation
- Validated donation submission form.
- Image upload through Supabase Storage.
- New donations require administrator approval before becoming publicly available.

### 5. Donation Requests & Inventory
- Beneficiaries can request specific quantities.
- Available stock is reserved immediately when a request is submitted.
- Reserved quantities are returned when requests are cancelled or rejected.

### 6. User Activity & Personalization
- My Activity page.
- Notifications.
- User profile management.
- Language preferences: Arabic, English, and French.
- Light, Dark, and System themes.
- Notification preferences.

### 7. Admin Dashboard
- Centralized administrative dashboard.
- Statistics and charts.
- Approve, reject, and delete donations.
- Accept or reject beneficiary requests.
- Block users.
- CSV data export.

---

## Technologies Used

| Category | Technology |
|---|---|
| Programming Language | C++17 |
| Desktop UI | Win32 API |
| Graphics | GDI+ |
| Networking | WinHTTP |
| Data Format | JSON |
| Backend | Supabase |
| Database | PostgreSQL |
| Authentication | Supabase Auth |
| File Storage | Supabase Storage |
| Database Security | Row Level Security (RLS) |
| Local Credential Protection | Windows DPAPI |
| Development Environment | Visual Studio 2022 |

### Technical Highlights
- Custom-drawn desktop interface using Win32 API and GDI+.
- Double-buffered rendering to reduce flickering.
- DPI-aware interface.
- RTL layout mirroring for Arabic.
- Custom JSON parsing.
- HTTPS-only networking.
- Database-level validation and authorization.
- SQL functions and triggers for critical operations.

---

## Project Structure

```text
Sanad/
│
├── Project4/
│   ├── assets/
│   ├── Main.cpp
│   ├── PageBase.*
│   ├── Auth.*
│   ├── Rest.*
│   ├── Http.*
│   ├── Loc.h
│   └── Sanad.rc
│
├── database/
│   ├── sanad_00_base_schema.sql
│   ├── sanad_pages_8_11.sql
│   ├── sanad_signup_trigger.sql
│   ├── sanad_02_pages_5_6_7.sql
│   ├── sanad_03_quantity_and_status.sql
│   ├── sanad_04_admin_approval.sql
│   ├── sanad_05_admin_notifications.sql
│   └── sanad_01_seed_demo_data.sql
│
├── docs/
│   └── screenshots/
│       ├── 1_Home.png
│       ├── 2_Find_Donations.png
│       ├── 3_My_Activity.png
│       ├── 4_Notifications.png
│       ├── 5_Profile.png
│       ├── 7_Settings.png
│       ├── 8_Admin_Dashboard.png
│       ├── Sanad_app_tour.png
│       └── Sanad_architecture.png
│
├── Project4.slnx
├── README.md
├── .gitignore
└── LICENSE
```

---

## Getting Started

### 1. Requirements

Before building the application, make sure you have:

- Windows 10 or Windows 11.
- Visual Studio 2022.
- Desktop development with C++ workload.
- Windows SDK.
- A Supabase account.

### 2. Supabase Configuration

1. Create a new project at [Supabase](https://supabase.com).
2. Open the SQL Editor.
3. Execute the database scripts in the following order:

```text
sanad_00_base_schema.sql
sanad_pages_8_11.sql
sanad_signup_trigger.sql
sanad_02_pages_5_6_7.sql
sanad_03_quantity_and_status.sql
sanad_04_admin_approval.sql
sanad_05_admin_notifications.sql
```

**Optional:** Execute `sanad_01_seed_demo_data.sql` after registering a user to populate demo data.

4. Assign administrator privileges to your account:

```sql
UPDATE public.profiles
SET role = 'admin'
WHERE email = 'you@example.com';
```

Replace the email with your registered account email.

### 3. Application Configuration

1. Open the solution in Visual Studio 2022.
2. Navigate to the `Project4` directory.
3. Copy `Secrets.example.h` and rename the copy to `Secrets.h`.
4. Configure your Supabase credentials:

   - Supabase Project URL.
   - Supabase anon (public) key.

**Important:** Never include your `service_role` key in the desktop application or commit private credentials to GitHub.

5. Place your application logo at:

```text
Project4/assets/logo.png
```

6. To generate the application icon, run:

```powershell
Project4/Make-Icon-From-Logo.ps1
```

### 4. Build the Application

1. Open the solution using Visual Studio 2022.
2. Select the `Release` configuration.
3. Select the `x64` platform.
4. Build the solution.

The Release configuration uses the static runtime (`/MT`), allowing the executable to run on Windows 10/11 without requiring the Visual C++ runtime to be installed separately.

---

## Security

Security is implemented across both the desktop application and the backend.

- **HTTPS:** All application network communication uses HTTPS.
- **Row Level Security:** Database access is protected through PostgreSQL RLS policies.
- **Authentication:** User authentication is handled by Supabase Auth.
- **Credential Protection:** Remember Me credentials are protected using Windows DPAPI.
- **Database Operations:** SQL functions and triggers handle important database operations.
- **Administrative Access:** Administrative operations are protected by backend authorization rules.

---

## Roadmap

Potential future improvements include:

- Donor-side request acceptance.
- Map and GPS integration.
- Mobile application.
- Push notifications.
- Donor ratings and reviews.
- Automatic hiding of expired food donations.

---

## License

This project is licensed under the **MIT License**. See the [LICENSE](LICENSE) file for details.

---

**Sanad (سند) – Connecting generosity with those who need it.**
