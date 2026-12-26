-- ============================================================================
-- Sanad - quantity reservation + instant publishing. Run AFTER sanad_02_pages_5_6_7.sql. Safe to re-run.
--  * New donations are published immediately (status 'available').
--  * When someone requests N units, N is taken off the donation at once. At 0 left the donation becomes 'reserved'
--    (it disappears from the Available lists). Cancelled / rejected requests give the units back.
--  * "Confirm Received" completes the donation only when nothing is left and no other request is open.
-- ============================================================================

-- quantity may now reach 0
alter table public.donations drop constraint if exists donations_quantity_check;
alter table public.donations drop constraint if exists donations_quantity_chk;
alter table public.donations add constraint donations_quantity_chk check (quantity between 0 and 10000);
alter table public.donations alter column status set default 'available';

-- anybody can publish; the row is visible immediately
drop policy if exists donations_insert on public.donations;
create policy donations_insert on public.donations for insert to authenticated
  with check (donor_id = auth.uid() and status = 'available' and quantity >= 1
              and not coalesce((select is_blocked from public.profiles where id = auth.uid()), false));

-- request creation: takes the quantity off the donation (row is locked, so two people can't take the same unit)
create or replace function public.create_donation_request(
  p_donation_id uuid, p_quantity int, p_full_name text, p_phone text, p_governorate text,
  p_city text, p_pickup_location text, p_pickup_date date, p_message text
) returns uuid language plpgsql security definer set search_path = public as $$
declare v_uid uuid := auth.uid(); v_d public.donations%rowtype; v_id uuid;
begin
  if v_uid is null or exists (select 1 from profiles where id = v_uid and is_blocked) then raise exception 'ERR_AUTH'; end if;
  select * into v_d from donations where id = p_donation_id and status = 'available' for update;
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

  update donations
     set quantity = quantity - p_quantity,
         status = case when quantity - p_quantity <= 0 then 'reserved' else status end
   where id = p_donation_id;
  return v_id;
end $$;

-- cancelled / rejected requests give the units back (and reopen a 'reserved' donation)
create or replace function public.restore_donation_qty() returns trigger language plpgsql security definer set search_path = public as $$
begin
  if new.status in ('cancelled','rejected') and old.status in ('pending','accepted') then
    update donations
       set quantity = quantity + new.quantity,
           status = case when status = 'reserved' then 'available' else status end
     where id = new.donation_id and status in ('available','reserved');
  end if;
  return new;
end $$;
drop trigger if exists trg_restore_qty on public.requests;
create trigger trg_restore_qty after update of status on public.requests
  for each row execute function public.restore_donation_qty();

-- the donor cancels the whole donation: its open requests are cancelled too (the requesters get a notification)
create or replace function public.cancel_donation(p_id uuid) returns void language plpgsql security definer set search_path = public as $$
begin
  update donations set status = 'cancelled' where id = p_id and donor_id = auth.uid() and status in ('available','pending','reserved');
  if not found then raise exception 'Cannot cancel this donation'; end if;
  update requests set status = 'cancelled' where donation_id = p_id and status in ('pending','accepted');
end $$;

-- confirming the receipt completes the donation only when everything has been given out
create or replace function public.confirm_received(p_id uuid) returns void language plpgsql security definer set search_path = public as $$
declare did uuid;
begin
  update requests set status = 'received' where id = p_id and requester_id = auth.uid() and status = 'accepted' returning donation_id into did;
  if did is null then raise exception 'Cannot confirm this request'; end if;
  update donations set status = 'completed'
   where id = did and quantity = 0
     and not exists (select 1 from requests where donation_id = did and status in ('pending','accepted'));
end $$;

grant execute on function public.create_donation_request(uuid,int,text,text,text,text,text,date,text), public.cancel_donation(uuid), public.confirm_received(uuid) to authenticated;
