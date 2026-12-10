import {createServer} from './app.mjs';
const port=Number(process.env.PORT||8787);
createServer().listen(port,'127.0.0.1',()=>console.log(`Protected local portal: http://127.0.0.1:${port}/vis147a`));
