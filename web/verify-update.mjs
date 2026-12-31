// Pages can verify and publish a signed release. It has no signing authority.
import {readFileSync} from 'node:fs'
import {join} from 'node:path'
import {constants,createHash,createPublicKey,verify} from 'node:crypto'
import {strict as assert} from 'node:assert'

const [dir, version]=process.argv.slice(2)
const header=readFileSync(new URL('../engine/publisher.hpp',import.meta.url),'utf8')
const bytes=name=>Buffer.from(header.match(new RegExp(name+'\\[\\]="([0-9A-F]+)"'))[1],'hex')
const key=createPublicKey({key:bytes('publisherDER'),format:'der',type:'pkcs1'})
const {n,e}=key.export({format:'jwk'})
assert.equal(e,'AQAB')
assert.equal(n,bytes('publisherModulus').toString('base64url'))
assert.equal(key.asymmetricKeyDetails.modulusLength,3072)
const chunks=[Buffer.from('PokeTrail-1\n'+version+'\n','ascii')]
for(const name of ['PokeTrail-'+version+'.exe','PokeTrail-'+version+'-macOS.zip']){
 const file=readFileSync(join(dir,name))
 assert(file.length>0&&file.length<=25*1024*1024)
 const size=Buffer.alloc(4)
 size.writeUInt32LE(file.length)
 chunks.push(size,createHash('sha256').update(file).digest())
}
const feed=readFileSync(join(dir,'update-v1.bin'))
const body=Buffer.concat(chunks)
assert.equal(feed.length,body.length+384)
assert(feed.subarray(0,body.length).equals(body),'Release files differ from the signed manifest')
assert(verify('sha256',body,{key,padding:constants.RSA_PKCS1_PSS_PADDING,saltLength:32},
  feed.subarray(body.length)),'Invalid release signature')
console.log('Verified signed update for Windows and macOS',version)
