// Shared gRPC clients and fixtures for the integration tests.
const assert = require('node:assert');
const { join } = require('node:path');
const { randomBytes } = require('node:crypto');
const grpc = require('@grpc/grpc-js');
const protoLoader = require('@grpc/proto-loader');

const root = process.env.PROTO_DIR ?? join(__dirname, '..', '..', 'proto');
const pkg = grpc.loadPackageDefinition(
  protoLoader.loadSync(['auth/auth.proto', 'character/character.proto', 'admin/admin.proto', 'economy/economy.proto'], {
    includeDirs: [root],
    defaults: true,
  }),
).rp;

const address = process.env.BACKEND_ADDRESS ?? '127.0.0.1:50051';
const creds = grpc.credentials.createInsecure();
const auth = new pkg.auth.AuthService(address, creds);
const admin = new pkg.admin.AdminService(address, creds);
const economy = new pkg.economy.EconomyService(address, creds);
const characters = new pkg.character.CharacterService(address, creds);

function call(client, method, request, secret = process.env.GRPC_SHARED_SECRET) {
  const metadata = new grpc.Metadata();
  metadata.set('x-server-secret', secret);
  return new Promise((resolve, reject) => {
    client[method](request, metadata, (err, res) => (err ? reject(err) : resolve(res)));
  });
}

const letters = () =>
  [...randomBytes(8)].map((b) => String.fromCharCode(97 + (b % 26))).join('');

async function newAccount(serverId = 'test-1') {
  const username = `u_${letters()}`;
  const res = await call(auth, 'Register', { username, password: 'secreta123', serverId });
  assert.equal(res.status, 1);
  return { username, session: { accountId: res.accountId, sessionToken: res.sessionToken } };
}

async function newCharacter(session) {
  const name = letters();
  const res = await call(characters, 'CreateCharacter', {
    ...session,
    name: `${name[0].toUpperCase()}${name.slice(1)}_Prueba`,
  });
  assert.equal(res.status, 1);
  return res.character.id;
}

module.exports = { grpc, auth, admin, economy, characters, call, letters, newAccount, newCharacter };
