-- ============================================================================
-- Sanad - notifications for the ADMINS. Run AFTER sanad_04_admin_approval.sql. Safe to re-run.
--  * New donation waiting for approval  -> every admin is notified, with the DONOR'S NAME and the donation title.
--  * New request on a donation          -> every admin is notified (admins accept requests).
--  * A donation is reported             -> every admin is notified, with the reporter's name.
-- ============================================================================
create or replace function public.notify_admins_new_donation() returns trigger language plpgsql security definer set search_path = public as $$
declare v_name text;
begin
  if new.status <> 'pending' then return new; end if;
  select coalesce(nullif(trim(full_name), ''), 'A donor') into v_name from profiles where id = new.donor_id;
  insert into notifications (user_id, title, message, type)
  select p.id, 'New donation awaiting approval',
         v_name || ' submitted "' || new.title || '" (' || new.category || ', quantity ' || new.quantity || '). Review it in the Admin Dashboard.',
         'donation'
  from profiles p where p.role = 'admin' and not coalesce(p.is_blocked, false);
  return new;
end $$;
drop trigger if exists trg_notify_admins_donation on public.donations;
create trigger trg_notify_admins_donation after insert on public.donations
  for each row execute function public.notify_admins_new_donation();

create or replace function public.notify_admins_new_request() returns trigger language plpgsql security definer set search_path = public as $$
declare v_title text; v_donor text;
begin
  select d.title, coalesce(nullif(trim(p.full_name), ''), 'the donor') into v_title, v_donor
    from donations d join profiles p on p.id = d.donor_id where d.id = new.donation_id;
  insert into notifications (user_id, title, message, type)
  select a.id, 'New request to review',
         coalesce(new.full_name, 'A user') || ' requested ' || new.quantity || ' of "' || v_title || '" (donor: ' || v_donor || ').',
         'request'
  from profiles a where a.role = 'admin' and not coalesce(a.is_blocked, false);
  return new;
end $$;
drop trigger if exists trg_notify_admins_request on public.requests;
create trigger trg_notify_admins_request after insert on public.requests
  for each row execute function public.notify_admins_new_request();

create or replace function public.notify_admins_report() returns trigger language plpgsql security definer set search_path = public as $$
declare v_title text; v_name text;
begin
  select title into v_title from donations where id = new.donation_id;
  select coalesce(nullif(trim(full_name), ''), 'A user') into v_name from profiles where id = new.reporter_id;
  insert into notifications (user_id, title, message, type)
  select a.id, 'Donation reported', v_name || ' reported the donation "' || coalesce(v_title, '?') || '".', 'warning'
  from profiles a where a.role = 'admin' and not coalesce(a.is_blocked, false);
  return new;
end $$;
drop trigger if exists trg_notify_admins_report on public.donation_reports;
create trigger trg_notify_admins_report after insert on public.donation_reports
  for each row execute function public.notify_admins_report();
