import {passwordHash} from '../server/app.mjs';
let input='';for await(const chunk of process.stdin)input+=chunk;
const password=input.trimEnd();if(password.length<16)throw new Error('Use at least sixteen characters. Read the password from stdin; do not place it in source or a command argument.');
console.log(passwordHash(password));
