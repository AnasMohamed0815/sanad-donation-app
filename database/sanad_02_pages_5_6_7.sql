-- ============================================================================
-- Sanad - pages 5 (Donation Details), 6 (Add Donation), 7 (Request Donation).
-- Run AFTER sanad_00_base_schema.sql, sanad_pages_8_11.sql and sanad_signup_trigger.sql. Safe to re-run.
-- ============================================================================

-- ---------------------------------------------------------------- donations: new columns (Page 6)
alter table public.donations
  add column if not exists item_condition text,
  add column if not exists pickup_location text,
  add column if not exists pickup_availability text;
alter table public.donations alter column donor_id set default auth.uid();

alter table public.donations drop constraint if exists donations_condition_chk;
alter table public.donations add constraint donations_condition_chk
  check (item_condition is null or item_condition in ('new','like_new','good','fair','needs_repair')) not valid;
alter table public.donations drop constraint if exists donations_avail_chk;
alter table public.donations add constraint donations_avail_chk
  check (pickup_availability is null or pickup_availability in ('morning','afternoon','evening','weekend','anytime')) not valid;
alter table public.donations drop constraint if exists donations_pickup_len_chk;
alter table public.donations add constraint donations_pickup_len_chk
  check (pickup_location is null or char_length(pickup_location) <= 200) not valid;
alter table public.donations drop constraint if exists food_needs_expiry;
alter table public.donations add constraint food_needs_expiry check (category <> 'food' or expiry_date is not null) not valid;

grant update (item_condition, pickup_location, pickup_availability) on public.donations to authenticated;

-- ---------------------------------------------------------------- requests: beneficiary data (Page 7)
alter table public.requests
  add column if not exists full_name text,
  add column if not exists phone text,
  add column if not exists governorate text,
  add column if not exists city text,
  add column if not exists pickup_location text,
  add column if not exists pickup_date date;

alter table public.requests drop constraint if exists requests_phone_chk;
alter table public.requests add constraint requests_phone_chk check (phone is null or phone ~ '^01[0125][0-9]{8}$') not valid;

create unique index if not exists requests_one_pending on public.requests (donation_id, requester_id) where status = 'pending';

-- requests are created ONLY through create_donation_request() (it validates everything on the server)
drop policy if exists requests_insert on public.requests;
revoke insert on public.requests from authenticated;

-- ---------------------------------------------------------------- reports (Page 5: "Report Donation")
create table if not exists public.donation_reports (
  id uuid primary key default gen_random_uuid(),
  donation_id uuid not null references public.donations (id) on delete cascade,
  reporter_id uuid not null references public.profiles (id) on delete cascade,
  reason text not null default 'user_report' check (char_length(reason) <= 300),
  created_at timestamptz not null default now(),
  unique (donation_id, reporter_id)
);
alter table public.donation_reports enable row level security;
drop policy if exists reports_admin_read on public.donation_reports;
create policy reports_admin_read on public.donation_reports for select to authenticated using (public.is_admin());

-- ---------------------------------------------------------------- one-donation view used by Details / Request pages
-- Shows the donor's FIRST NAME only (no phone / email). Runs with the owner's rights and filters by auth.uid() itself.
create or replace view public.v_donation_details as
select d.id, d.title, d.description, d.category, d.quantity, d.item_condition, d.governorate, d.area, d.city,
       d.pickup_location, d.pickup_availability, d.expiry_date, d.status, d.created_at, d.image_url, d.donor_id,
       split_part(coalesce(p.full_name, ''), ' ', 1) as donor_name,
       p.governorate as donor_governorate,
       exists (select 1 from public.requests r where r.donation_id = d.id and r.requester_id = auth.uid() and r.status = 'pending') as already_requested
from public.donations d
join public.profiles p on p.id = d.donor_id
where d.status in ('available','reserved','completed') or d.donor_id = auth.uid() or public.is_admin();

revoke all on public.v_donation_details from anon;
grant select on public.v_donation_details to authenticated;

-- ---------------------------------------------------------------- secure request creation
create or replace function public.create_donation_request(
  p_donation_id uuid, p_quantity int, p_full_name text, p_phone text, p_governorate text,
  p_city text, p_pickup_location text, p_pickup_date date, p_message text
) returns uuid language plpgsql security definer set search_path = public as $$
declare v_uid uuid := auth.uid(); v_d public.donations%rowtype; v_id uuid;
begin
  if v_uid is null or exists (select 1 from profiles where id = v_uid and is_blocked) then raise exception 'ERR_AUTH'; end if;
  select * into v_d from donations where id = p_donation_id and status = 'available';
  if not found then raise exception 'ERR_NOT_FOUND'; end if;
  if v_d.donor_id = v_uid then raise exception 'ERR_OWN'; end if;
  if p_quantity is null or p_quantity < 1 or p_quantity > v_d.quantity then raise exception 'ERR_QTY'; end if;
  if p_pickup_date is null or p_pickup_date < current_date or p_pickup_date > current_date + 60 then raise exception 'ERR_INVALID'; end if;
  if char_length(trim(coalesce(p_full_name,''))) not between 3 and 80
     or coalesce(p_phone,'') !~ '^01[0125][0-9]{8}$'
     or char_length(trim(coalesce(p_city,''))) not between 2 and 60
     or char_length(trim(coalesce(p_pickup_location,''))) not between 5 and 150
     or char_length(coalesce(p_message,'')) > 500
     or coalesce(p_governorate,'') = '' then raise exception 'ERR_INVALID'; end if;

  insert into requests (donation_id, requester_id, quantity, full_name, phone, governorate, city, pickup_location, pickup_date, note)
  values (p_donation_id, v_uid, p_quantity, trim(p_full_name), p_phone, p_governorate, trim(p_city), trim(p_pickup_location),
          p_pickup_date, nullif(trim(coalesce(p_message,'')), ''))
  returning id into v_id;
  return v_id;
end $$;

create or replace function public.report_donation(p_donation_id uuid, p_reason text default 'user_report')
returns void language plpgsql security definer set search_path = public as $$
begin
  if auth.uid() is null then raise exception 'ERR_AUTH'; end if;
  if not exists (select 1 from donations where id = p_donation_id) then raise exception 'ERR_NOT_FOUND'; end if;
  insert into donation_reports (donation_id, reporter_id, reason) values (p_donation_id, auth.uid(), left(coalesce(p_reason,'user_report'), 300));
end $$;

revoke execute on function public.create_donation_request(uuid,int,text,text,text,text,text,date,text) from public, anon;
revoke execute on function public.report_donation(uuid,text) from public, anon;
grant execute on function public.create_donation_request(uuid,int,text,text,text,text,text,date,text) to authenticated;
grant execute on function public.report_donation(uuid,text) to authenticated;
