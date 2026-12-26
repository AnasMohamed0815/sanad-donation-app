-- Run once in Supabase > SQL Editor (after sanad_pages_8_11.sql).
-- Creates the profile row automatically when someone signs up from the desktop app.
-- Everything comes from the sign-up form's metadata, so it is length-limited and role is ALWAYS 'user'
-- (nobody can make themselves admin from the form).
create or replace function public.handle_new_user() returns trigger language plpgsql security definer set search_path = public as $$
declare m jsonb := coalesce(new.raw_user_meta_data, '{}'::jsonb);
begin
  insert into public.profiles (id, full_name, email, phone, governorate, area, preferred_language, role)
  values (new.id,
          left(coalesce(m->>'full_name', ''), 80),
          new.email,
          left(coalesce(m->>'phone', ''), 20),
          left(coalesce(m->>'governorate', ''), 40),
          left(coalesce(m->>'area', ''), 60),
          case when m->>'preferred_language' in ('ar','en','fr') then m->>'preferred_language' else 'en' end,
          'user')
  on conflict (id) do nothing;
  return new;
end $$;

drop trigger if exists on_auth_user_created on auth.users;
create trigger on_auth_user_created after insert on auth.users
  for each row execute function public.handle_new_user();

-- Supabase dashboard > Authentication:
--   * Providers > Email: keep "Confirm email" ON (recommended). The app then tells the user to confirm and log in.
--   * Password policy: minimum length 8.
