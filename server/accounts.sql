-- Run once in a dedicated Supabase project. Only the RPC is public.
begin;
create schema if not exists extensions;
create extension if not exists pgcrypto with schema extensions;
create schema cb_private;
revoke all on schema cb_private from public;
create table cb_private.players (
    username text primary key,
    verifier text not null,
    session_hash bytea,
    expires timestamptz,
    retry_after timestamptz,
    revision bigint not null default 0,
    snapshot text not null default '|'
);
alter table cb_private.players enable row level security;

create function public.cb_account(op text, handle text, proof text, payload text)
returns text language plpgsql security definer set search_path = '' as $$
declare
    who text := lower(handle collate "C");
    account cb_private.players%rowtype;
    token text;
    password_text text;
    next_revision bigint;
begin
    if handle is null or proof is null or payload is null or
       handle !~ '^[a-zA-Z0-9_. -]{1,49}$' or handle <> trim(handle) then
        return 'invalid';
    end if;
    if op in ('login','register') then
        if proof !~ '^([0-9a-f]{2}){8,72}$' then return 'invalid'; end if;
        password_text := convert_from(decode(proof,'hex'),'UTF8');
        if op = 'register' then
            insert into cb_private.players(username,verifier)
            values(who,extensions.crypt(password_text,extensions.gen_salt('bf',12)))
            on conflict do nothing;
            if not found then return 'taken'; end if;
        end if;
        select * into account from cb_private.players where username=who for update;
        if not found or account.retry_after > clock_timestamp() or
           extensions.crypt(password_text,account.verifier) <> account.verifier then
            update cb_private.players set retry_after=clock_timestamp()+interval '2 seconds'
             where username=who and (retry_after is null or retry_after <= clock_timestamp());
            return 'denied';
        end if;
        token := encode(extensions.gen_random_bytes(32),'hex');
        update cb_private.players set session_hash=extensions.digest(token,'sha256'),
            expires=now()+interval '24 hours', retry_after=null where username=who;
        return token || ':' || account.revision || ':' || account.snapshot;
    end if;
    if proof !~ '^[0-9a-f]{64}$' then return 'denied'; end if;
    if op = 'logout' then
        update cb_private.players set session_hash=null where username=who
            and session_hash=extensions.digest(proof,'sha256');
        return 'ok';
    end if;
    if op = 'sync' and length(payload) <= 524300 and
       payload ~ '^[0-9]{1,12}:[0-9a-f]*[|][0-9a-f]*$' then
        update cb_private.players set snapshot=split_part(payload,':',2), revision=revision+1
          where username=who and session_hash=extensions.digest(proof,'sha256')
          and expires>now() and revision=split_part(payload,':',1)::bigint
          returning revision into next_revision;
        if found then return next_revision::text; end if;
    end if;
    return 'denied';
end;
$$;
revoke all on function public.cb_account(text,text,text,text) from public;
grant execute on function public.cb_account(text,text,text,text) to anon;
commit;
