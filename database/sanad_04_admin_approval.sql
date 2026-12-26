-- ============================================================================
-- Sanad - donations need ADMIN APPROVAL before they are published. Run AFTER sanad_03_quantity_and_status.sql. Safe to re-run.
--  * New donations start as 'pending' (visible only to the donor and the admins).
--  * The admin approves ('available' = published) or rejects them from the Admin Dashboard.
--  * The donor gets a notification for the decision.
-- ============================================================================
alter table public.donations alter column status set default 'pending';

drop policy if exists donations_insert on public.donations;
create policy donations_insert on public.donations for insert to authenticated
  with check (donor_id = auth.uid() and status = 'pending' and quantity >= 1
              and not coalesce((select is_blocked from public.profiles where id = auth.uid()), false));

create or replace function public.notify_donation_decision() returns trigger language plpgsql security definer set search_path = public as $$
begin
  if old.status = 'pending' and new.status = 'available' then
    insert into notifications (user_id, title, message, type)
    values (new.donor_id, 'Donation approved', 'Your donation "' || new.title || '" was approved and is now published.', 'success');
  elsif old.status = 'pending' and new.status = 'rejected' then
    insert into notifications (user_id, title, message, type)
    values (new.donor_id, 'Donation rejected', 'Your donation "' || new.title || '" was not approved by the administrators.', 'warning');
  end if;
  return new;
end $$;
drop trigger if exists trg_notify_donation_decision on public.donations;
create trigger trg_notify_donation_decision after update of status on public.donations
  for each row execute function public.notify_donation_decision();
