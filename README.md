# Sanad – Charity Donation Management System

**Sanad (سند)** is a Windows desktop application designed to make charitable donations more organized, accessible, and trackable. It connects donors who have unused items with beneficiaries who need them through a structured donation and request management system.

The application supports **Arabic, English, and French**, with full Right-to-Left (RTL) interface support for Arabic.

**[Download the latest release](https://github.com/AnasMohamed0815/sanad-donation-app/releases/latest)**

## Application Tour

![Sanad Application Tour](docs/screenshots/Sanad_app_tour.png)

## Screenshots

| Home | Find Donations |
|---|---|
| ![Home](docs/screenshots/1_Home.png) | ![Find Donations](docs/screenshots/2_Find_Donations.png) |

| My Activity | Notifications |
|---|---|
| ![My Activity](docs/screenshots/3_My_Activity.png) | ![Notifications](docs/screenshots/4_Notifications.png) |

| Profile | Settings |
|---|---|
| ![Profile](docs/screenshots/5_Profile.png) | ![Settings](docs/screenshots/7_Settings.png) |

### Admin Dashboard

![Admin Dashboard](docs/screenshots/8_Admin_Dashboard.png)

## Architecture

![Sanad Architecture](docs/screenshots/Sanad_architecture.png)

## Main Features

### 1. User Authentication and Account Management

- User registration and login using Supabase Authentication.
- Password reset functionality.
- Profile management and profile picture support.
- Secure password change with current-password verification.
- Remember Me functionality using Windows DPAPI encryption.
- User account blocking and unblocking by administrators.

### 2. Donation Management

- Create donations with descriptions, categories, quantities, conditions, and images.
- Edit or cancel personal donations.
- Donation approval and rejection by administrators.
- Donation status tracking.
- Automatic availability and quantity management.

### 3. Find Donations

- Browse available donations.
- Search by donation name or area.
- Filter by category, governorate, area, and status.
- Sort donations by date, quantity, or name.
- Pagination for large donation lists.
- View detailed donation information, including images, quantity, condition, donor information, and pickup location.
- Request donations, report inappropriate listings, and share donation information.

### 4. Quantity-Based Donation Requests

- Beneficiaries can request a specific quantity instead of the entire donation.
- Requested quantities are reserved automatically.
- Administrators can accept, reject, or complete requests.
- Users can cancel their requests.
- Beneficiaries can confirm that they have received the requested items.
- Donation quantities and statuses are updated according to request activity.

### 5. My Activity

- View personal donations and requests.
- Track received donations.
- View activity statistics.
- Manage personal donation listings.
- Cancel requests and confirm received items.
- Monitor donation and request statuses.

### 6. Notifications

- Notifications for new donation requests.
- Updates about donation approvals and rejections.
- Notifications when request statuses change.
- Separate All, Unread, and Read notification tabs.
- Mark notifications as read.
- Delete individual notifications or clear all notifications.

### 7. Admin Dashboard

- View system-wide statistics.
- Approve, reject, and delete donations.
- Accept, reject, and complete donation requests.
- Block and unblock user accounts.
- Monitor donation activity.
- View charts and statistics by category, governorate, and month.
- Export administrative reports to CSV.

### 8. Personalization and Settings

- Arabic, English, and French language support.
- Full RTL layout support.
- Light, Dark, and System themes.
- Notification preferences.
- Remember Me settings.

### 9. Sharing

- Share donation details through WhatsApp, Telegram, and email.
- Copy donation details directly.

## Technologies Used

| Technology | Purpose |
|---|---|
| C++17 | Core application development |
| Win32 API | Native Windows desktop interface |
| GDI+ | Graphics, drawing, and image rendering |
| Supabase | Backend services and database |
| PostgreSQL | Relational database |
| Supabase Auth | User authentication |
| Supabase Storage | Donation images and profile pictures |
| Row Level Security (RLS) | Database access control |
| Windows DPAPI | Local sensitive-data protection |
| HTTPS | Secure communication with Supabase |
| Visual Studio | Development environment |

## Technical Highlights

- Native Windows desktop application built using C++17.
- Custom graphical interface implemented with Win32 API and GDI+.
- No custom backend server is required.
- Supabase provides authentication, database, and storage services.
- Database operations are protected using Row Level Security policies.
- Quantity-based request management with automatic reservation and status updates.
- Multilingual interface with Arabic RTL support.
- Local Remember Me credentials are protected using Windows DPAPI.
- CSV export for administrative reporting.
- Structured database scripts for setting up the backend.

## Project Structure

```text
sanad-donation-app/
│
├── Sanad/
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
├── Sanad.slnx
├── README.md
├── .gitignore
└── LICENSE
```

## Getting Started

### 1. Requirements

Before building the application, make sure you have:

- Windows 10 or Windows 11.
- Visual Studio 2026 with Platform Toolset **v145**.
- Desktop development with C++ workload.
- Windows SDK.
- A Supabase account.

**Visual Studio 2022 compatibility:** If you are using Visual Studio 2022, change the project's Platform Toolset to **v143** in the project properties, provided the remaining project configuration is compatible.

### 2. Supabase

1. Create a Supabase project and open the **SQL Editor**.
2. Run the scripts from the `database/` directory in this exact order:

   ```text
   sanad_00_base_schema.sql
   -> sanad_pages_8_11.sql
   -> sanad_signup_trigger.sql
   -> sanad_02_pages_5_6_7.sql
   -> sanad_03_quantity_and_status.sql
   -> sanad_04_admin_approval.sql
   -> sanad_05_admin_notifications.sql
   ```

   **Optional:** Run `sanad_01_seed_demo_data.sql` after registering a user.

3. Make your account an administrator by running the following SQL command, replacing the email with your registered account's email:

   ```sql
   UPDATE public.profiles
   SET role = 'admin'
   WHERE email = 'you@example.com';
   ```

4. **Password Reset (SMTP):** To enable password reset emails, go to **Authentication → SMTP Settings**, configure a custom SMTP server, and make sure the Reset Password email template contains:

   ```text
   {{ .Token }}
   ```

### 3. Application Configuration

1. Open the project in Visual Studio.
2. Locate `Secrets.example.h`.
3. Create your local `Secrets.h` file using the example configuration.
4. Add your Supabase project URL and public anon key.
5. Make sure `Secrets.h` is excluded from Git and is never uploaded to the public repository.

### 4. Build and Run

1. Open `Sanad.slnx` in Visual Studio.
2. Select the required configuration, such as **Release**.
3. Select the appropriate platform.
4. Build the solution.
5. Run the generated application executable.

## Security

Security is an important part of the Sanad architecture.

- Supabase Authentication handles user authentication.
- Row Level Security policies restrict database access according to user permissions.
- Administrative operations are protected by role-based authorization.
- The application uses the public anon key, not the Supabase service role key.
- HTTPS is used for communication with Supabase.
- Remember Me data is protected using Windows DPAPI.
- Sensitive local configuration files are excluded from version control.

**Important:** Never include your Supabase service role key or other private credentials in the desktop application or public repository.

## Future Improvements

Potential future improvements include:

- Donation location visualization using maps.
- More advanced donation tracking.
- Additional reporting and analytics.
- Expanded notification functionality.
- A mobile application.
- Additional accessibility and user-experience improvements.

## License

This project is licensed under the MIT License. See the [`LICENSE`](LICENSE) file for details.

---

**Sanad – Give · Share · Care**

Making charitable donations more organized, accessible, and trackable.
