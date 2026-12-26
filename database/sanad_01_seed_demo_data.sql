-- ============================================================================
-- Sanad - OPTIONAL: fills the database with realistic sample donations / notifications so the pages show data.
-- Run AFTER the three setup scripts AND after you registered at least one user in the app.
-- All sample donations belong to the first registered user. Safe to delete later:  delete from donations where description like '[sample]%';
-- ============================================================================
do $$
declare u uuid; u2 uuid;
begin
  select id into u from public.profiles order by created_at limit 1;
  if u is null then raise exception 'Register at least one user in the app first.'; end if;
  select id into u2 from public.profiles where id <> u order by created_at limit 1;

  insert into public.donations (donor_id, title, description, category, quantity, governorate, area, city, status, expiry_date, created_at) values
   (u, 'Warm winter blankets',     '[sample] Clean wool blankets',        'blankets',   6, 'Cairo',      'Nasr City',        'Cairo, Nasr City',        'available', null,                       now() - interval '1 day'),
   (u, 'Rice & pasta pack',        '[sample] Sealed packs, 10 pieces',    'food',      10, 'Giza',       'Dokki',            'Giza, Dokki',             'available', current_date + 12,          now() - interval '2 days'),
   (u, 'Kids winter jackets',      '[sample] Ages 6-10, good condition',  'clothes',    8, 'Alexandria', 'Smouha',           'Alexandria, Smouha',      'available', null,                       now() - interval '3 days'),
   (u, 'Children''s story books',  '[sample] Arabic stories',             'books',     12, 'Cairo',      'Maadi',            'Cairo, Maadi',            'available', null,                       now() - interval '5 days'),
   (u, 'Wooden dining table',      '[sample] 6 chairs not included',      'furniture',  1, 'Giza',       'Haram',            'Giza, Haram',             'available', null,                       now() - interval '8 days'),
   (u, 'Washing machine',          '[sample] Works perfectly',            'appliances', 1, 'Qalyubia',   'Shubra El Kheima', 'Qalyubia, Shubra',        'reserved',  null,                       now() - interval '12 days'),
   (u, 'Fresh bread box',          '[sample] Baked today',                'food',      20, 'Dakahlia',   'Mansoura',         'Dakahlia, Mansoura',      'available', current_date + 2,           now() - interval '4 hours'),
   (u, 'School uniform set',       '[sample] Size M',                     'clothes',    5, 'Cairo',      'Heliopolis',       'Cairo, Heliopolis',       'completed', null,                       now() - interval '40 days'),
   (u, 'University textbooks',     '[sample] Engineering first year',     'books',      9, 'Alexandria', 'Miami',            'Alexandria, Miami',       'available', null,                       now() - interval '20 days'),
   (u, 'Electric heater',          '[sample] 2 heaters',                  'appliances', 2, 'Sharqia',    'Zagazig',          'Sharqia, Zagazig',        'pending',   null,                       now() - interval '2 hours'),
   (u, 'Sofa set (3 pieces)',      '[sample] Needs a quick clean',        'furniture',  1, 'Giza',       'Dokki',            'Giza, Dokki',             'available', null,                       now() - interval '60 days'),
   (u, 'Canned beans carton',      '[sample] 6 cans per carton',          'food',       6, 'Cairo',      'Nasr City',        'Cairo, Nasr City',        'available', current_date + 90,          now() - interval '75 days'),
   (u, 'Double blanket',           '[sample] Light summer use',           'blankets',   4, 'Beheira',    'Damanhur',         'Beheira, Damanhur',       'available', null,                       now() - interval '100 days'),
   (u, 'Primary school supplies',  '[sample] Notebooks and pens',         'books',     15, 'Qalyubia',   'Banha',            'Qalyubia, Banha',         'available', null,                       now() - interval '150 days');

  insert into public.notifications (user_id, title, message, type, is_read, created_at) values
   (u, 'Welcome to Sanad',     'Share what you don''t need and brighten someone''s day.', 'system',   true,  now() - interval '2 days'),
   (u, 'Donation approved',    'Your donation "Warm winter blankets" is now live.',        'success',  false, now() - interval '1 day'),
   (u, 'Donation expires soon','Your food donation "Fresh bread box" expires in 2 days.',   'warning',  false, now() - interval '3 hours');

  -- a request needs a second user (requests to your own donation are not allowed)
  if u2 is not null then
    insert into public.requests (donation_id, requester_id, quantity, status)
    select id, u2, 1, 'pending' from public.donations where donor_id = u and title = 'Warm winter blankets' limit 1;
    insert into public.requests (donation_id, requester_id, quantity, status)
    select id, u2, 2, 'accepted' from public.donations where donor_id = u and title = 'Rice & pasta pack' limit 1;
  end if;
end $$;
