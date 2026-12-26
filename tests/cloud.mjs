// Isolated integration test. Uses local PostgreSQL (PGlite) and loopback only.
import { PGlite } from '@electric-sql/pglite'
import { pgcrypto } from '@electric-sql/pglite/contrib/pgcrypto'
import { readFileSync, mkdtempSync, mkdirSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { execFileSync, spawn } from 'node:child_process'
import { createServer } from 'node:http'
import assert from 'node:assert/strict'

const db = new PGlite({extensions:{pgcrypto}})
await db.exec('create role authenticated; create role anon')
await db.exec(readFileSync('server/accounts.sql','utf8'))
await db.exec('set role anon')
const server = createServer(async (req, res) => {
    let body = ''
    for await (const part of req) body += part
    const {op,handle,proof,payload} = JSON.parse(body)
    const result = await db.query('select public.cb_account($1,$2,$3,$4) as r',
                                  [op,handle,proof,payload])
    res.end(JSON.stringify(result.rows[0].r))
})
await new Promise(resolve => server.listen(0,'127.0.0.1',resolve))
const root = mkdtempSync(tmpdir()+'/cb-cloud-')
const game = root+'/game'
execFileSync('cc',['-std=c11','-DCB_TEST_LOOPBACK','-DCB_KEY="test"',
    '-DCB_HOST="'+server.address().port+'"','Source.c','game.c','console.c',
    'accounts.c','storage.c','-lcurl','-o',game])
async function run(device, input) {
    const cwd = root+'/'+device
    mkdirSync(cwd,{recursive:true})
    const child = spawn(game,[],{cwd})
    let out = ''
    child.stdout.on('data',d=>out+=d)
    child.stdin.end('\n'+input)
    await new Promise(resolve=>child.on('close',resolve))
    assert.equal(child.exitCode,0)
    assert(!out.includes('sample-password'))
    return out
}
try {
    const signup = '2\nOmer\nsample-password\nsample-password\n'
    const login = '1\nomer\nsample-password\n'
    assert.match(await run('first',signup+'1\n1\ni\nq\ne\n'),/Cloud sync active/)
    assert.match(await run('second',signup.replace('Omer','omer')+'4\n'),/Username already taken/)
    assert.match(await run('second',login+'2\nq\ne\n'),/Known prefix:/)
    await db.exec("reset role")
    const code = (await db.query("select snapshot from cb_private.players")).rows[0].snapshot
    const answer = Buffer.from(code.split('|')[0],'hex').toString().split('\n')[3].trim().replaceAll(' ','')
    await db.exec('set role anon')
    assert.match(await run('second',login+'2\n'+answer+'\nn\ne\n'),/CODE CRACKED/)
    assert.match(await run('first',login+'0\ne\n'),/Wins: 1/)
    assert.match(await run('first','1\nOmer\nwrong-password\n4\n'),/Incorrect username or password/)
    console.log('Account and cross-device tests passed')
} finally {
    server.close()
    await db.close()
}
