-- Run in Supabase > SQL Editor. Assumes tables: profiles(id), donations(id, donor_id, title, category, quantity, status, governorate, area, created_at),
-- requests(id, donation_id, requester_id, quantity, status, created_at), notifications(id, user_id, title, message, type, is_read, created_at).

-- 1) profile columns --------------------------------------------------------
alter table public.profiles
  add column if not exists email text, add column if not exists phone text, add column if not exists governorate text,
  add column if not exists area text, add column if not exists avatar_url text,
  add column if not exists role text default 'user', add column if not exists is_blocked boolean default false,
  add column if not exists created_at timestamptz default now(), add column if not exists preferred_language text default 'en',
  add column if not exists theme text default 'light', add column if not exists email_notifications boolean default true,
  add column if not exists app_notifications boolean default true;

-- users may edit ONLY these columns (so nobody can make themselves admin or unblock themselves)
revoke update on public.profiles from authenticated;
grant update (full_name, phone, governorate, area, avatar_url, preferred_language, theme, email_notifications, app_notifications)
  on public.profiles to authenticated;

create or replace function public.is_admin() returns boolean language sql stable security definer set search_path = public as $$
  select exists (select 1 from public.profiles where id = auth.uid() and role = 'admin' and coalesce(is_blocked,false) = false)
$$;

-- 2) notifications: each user sees / changes only their own -------------------
alter table public.notifications enable row level security;
drop policy if exists notif_own on public.notifications;
create policy notif_own on public.notifications for all to authenticated using (user_id = auth.uid()) with check (user_id = auth.uid());

-- 3) flat views (the desktop JSON parser reads flat rows). They filter by auth.uid() / is_admin() themselves.
create or replace view public.v_requests as
select r.id, r.donation_id, r.requester_id, r.quantity, r.status, r.created_at,
       d.title as donation_title, d.donor_id, pd.full_name as donor_name, pr.full_name as requester_name
from public.requests r
join public.donations d on d.id = r.donation_id
left join public.profiles pd on pd.id = d.donor_id
left join public.profiles pr on pr.id = r.requester_id
where r.requester_id = auth.uid() or d.donor_id = auth.uid() or public.is_admin();

create or replace view public.v_admin_donations as
select d.id, d.title, d.category, d.quantity, d.status, d.created_at, p.full_name as donor_name
from public.donations d left join public.profiles p on p.id = d.donor_id where public.is_admin();

create or replace view public.v_admin_users as
select p.id, p.full_name, p.email, p.phone, p.created_at, coalesce(p.is_blocked,false) as is_blocked
from public.profiles p where public.is_admin();

create or replace view public.v_admin_by_category as
select category as label, count(*)::int as cnt from public.donations where public.is_admin() and category is not null group by 1;

create or replace view public.v_admin_by_governorate as
select governorate as label, count(*)::int as cnt from public.donations where public.is_admin() and governorate is not null group by 1;

create or replace view public.v_admin_monthly as
select to_char(created_at, 'YYYY-MM') as label, count(*)::int as cnt from public.donations
where public.is_admin() and created_at > now() - interval '12 months' group by 1;

revoke all on public.v_requests, public.v_admin_donations, public.v_admin_users, public.v_admin_by_category,
  public.v_admin_by_governorate, public.v_admin_monthly from anon;
grant select on public.v_requests, public.v_admin_donations, public.v_admin_users, public.v_admin_by_category,
  public.v_admin_by_governorate, public.v_admin_monthly to authenticated;

-- 4) functions (security definer + explicit checks) --------------------------
create or replace function public.cancel_donation(p_id uuid) returns void language plpgsql security definer set search_path = public as $$
begin
  update donations set status = 'cancelled' where id = p_id and donor_id = auth.uid() and status in ('available','pending','reserved');
  if not found then raise exception 'Cannot cancel this donation'; end if;
end $$;

create or replace function public.cancel_request(p_id uuid) returns void language plpgsql security definer set search_path = public as $$
begin
  update requests set status = 'cancelled' where id = p_id and requester_id = auth.uid() and status in ('pending','accepted');
  if not found then raise exception 'Cannot cancel this request'; end if;
end $$;

create or replace function public.confirm_received(p_id uuid) returns void language plpgsql security definer set search_path = public as $$
declare did uuid;
begin
  update requests set status = 'received' where id = p_id and requester_id = auth.uid() and status = 'accepted' returning donation_id into did;
  if did is null then raise exception 'Cannot confirm this request'; end if;
  update donations set status = 'completed' where id = did;
end $$;

create or replace function public.admin_stats()
returns table(total_users int, total_donations int, available int, pending_donations int, total_requests int, pending_requests int, completed int)
language plpgsql security definer set search_path = public as $$
begin
  if not is_admin() then raise exception 'Access denied'; end if;
  return query select (select count(*) from profiles)::int, (select count(*) from donations)::int,
    (select count(*) from donations where status = 'available')::int, (select count(*) from donations where status = 'pending')::int,
    (select count(*) from requests)::int, (select count(*) from requests where status = 'pending')::int,
    (select count(*) from donations where status = 'completed')::int;
end $$;

create or replace function public.admin_set_donation_status(p_id uuid, p_status text) returns void language plpgsql security definer set search_path = public as $$
begin
  if not is_admin() then raise exception 'Access denied'; end if;
  if p_status not in ('available','pending','reserved','completed','rejected','cancelled') then raise exception 'Bad status'; end if;
  update donations set status = p_status where id = p_id;
end $$;

create or replace function public.admin_delete_donation(p_id uuid) returns void language plpgsql security definer set search_path = public as $$
begin
  if not is_admin() then raise exception 'Access denied'; end if;
  delete from donations where id = p_id;
end $$;

create or replace function public.admin_set_request_status(p_id uuid, p_status text) returns void language plpgsql security definer set search_path = public as $$
begin
  if not is_admin() then raise exception 'Access denied'; end if;
  if p_status not in ('pending','accepted','rejected','completed','cancelled','received') then raise exception 'Bad status'; end if;
  update requests set status = p_status where id = p_id;
end $$;

create or replace function public.admin_set_user_blocked(p_id uuid, p_blocked boolean) returns void language plpgsql security definer set search_path = public as $$
begin
  if not is_admin() then raise exception 'Access denied'; end if;
  if p_id = auth.uid() then raise exception 'You cannot block yourself'; end if;
  update profiles set is_blocked = p_blocked where id = p_id;
end $$;

revoke execute on all functions in schema public from anon;
grant execute on function public.cancel_donation(uuid), public.cancel_request(uuid), public.confirm_received(uuid),
  public.admin_stats(), public.admin_set_donation_status(uuid,text), public.admin_delete_donation(uuid),
  public.admin_set_request_status(uuid,text), public.admin_set_user_blocked(uuid,boolean) to authenticated;

-- 5) avatars bucket: public read, each user writes only inside its own folder ----------
insert into storage.buckets (id, name, public) values ('avatars', 'avatars', true) on conflict (id) do nothing;
drop policy if exists avatars_write on storage.objects;
create policy avatars_write on storage.objects for all to authenticated
  using (bucket_id = 'avatars' and (storage.foldername(name))[1] = auth.uid()::text)
  with check (bucket_id = 'avatars' and (storage.foldername(name))[1] = auth.uid()::text);

-- To make someone an admin (run manually, never from the app):
-- update public.profiles set role = 'admin' where id = '<USER-UUID>';
