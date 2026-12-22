// Reconstructed backend from the DevStation project API logic.
const express = require('express');
const si = require('systeminformation');
const os = require('os');
const net = require('net');
const https = require('https');
const { execFile } = require('node:child_process');
const path = require('node:path');
const app = express();
const PORT = 5000;
const githubUser = process.env.GITHUB_USERNAME || 'YOUR_GITHUB_USERNAME';
app.get('/', (_req, res) => res.send('DevStation Backend is running!'));
app.get('/api/stats', async (_req, res) => {
  try {
    const cpu = await si.currentLoad();
    const memory = await si.mem();
    res.json({
      cpuUsage: Number(cpu.currentLoad.toFixed(2)),
      ramUsage: Number(((memory.active / memory.total) * 100).toFixed(2)),
      totalRam: Number((memory.total / 1024 ** 3).toFixed(2)),
      uptime: os.uptime(), hostname: os.hostname(), platform: os.platform()
    });
  } catch (error) { res.status(500).json({ error: error.message }); }
});
function checkPort(port) {
  return new Promise(resolve => {
    const socket = new net.Socket();
    let settled = false;
    const finish = value => {
      if (settled) return;
      settled = true; socket.destroy(); resolve(value);
    };
    socket.setTimeout(1000);
    socket.once('connect', () => finish(true));
    socket.once('error', () => finish(false));
    socket.once('timeout', () => finish(false));
    socket.connect(port, '127.0.0.1');
  });
}
app.get('/api/services', async (_req, res) => {
  const [react, expressOnline, mysql] = await Promise.all([checkPort(5173), checkPort(PORT), checkPort(3306)]);
  res.json({react: react ? 'ONLINE' : 'OFFLINE', express: expressOnline ? 'ONLINE' : 'OFFLINE', mysql: mysql ? 'ONLINE' : 'OFFLINE'});
});
function checkInternet() {
  return new Promise(resolve => {
    const start = Date.now();
    const request = https.get('https://www.google.com/generate_204', response => {
      const latency = Date.now() - start;
      response.resume();
      resolve({status: response.statusCode === 204 ? 'ONLINE' : 'UNKNOWN', latency});
    });
    request.setTimeout(3000, () => request.destroy());
    request.on('error', () => resolve({status:'OFFLINE', latency:null}));
  });
}
app.get('/api/network', async (_req,res) => res.json(await checkInternet()));
let githubCache = null, githubLastFetch = 0;
app.get('/api/github', async (_req,res) => {
  if (githubUser === 'YOUR_GITHUB_USERNAME') return res.status(503).json({status:'UNCONFIGURED',error:'Set GITHUB_USERNAME'});
  if (githubCache && Date.now()-githubLastFetch < 300000) return res.json(githubCache);
  try {
    const response = await fetch('https://api.github.com/users/'+encodeURIComponent(githubUser), {
      headers:{'User-Agent':'DevStation',Accept:'application/vnd.github+json'},signal:AbortSignal.timeout(5000)
    });
    if (!response.ok) throw new Error('GitHub API status '+response.status);
    const data = await response.json();
    githubCache = {status:'ONLINE',username:data.login,repositories:data.public_repos,followers:data.followers,following:data.following};
    githubLastFetch = Date.now();
    res.json(githubCache);
  } catch(error) {res.status(503).json({status:'UNAVAILABLE',error:error.message});}
});
app.get('/api/spotify', (_req,res) => {
  execFile('py',['-3',path.join(__dirname,'spotify.py')],{timeout:4000,windowsHide:true},(error,stdout)=>{
    if(error) return res.status(503).json({status:'UNAVAILABLE'});
    try {res.json(JSON.parse(stdout));} catch {res.status(502).json({status:'INVALID'});}
  });
});
app.listen(PORT,'0.0.0.0',()=>console.log('DevStation server running on port '+PORT));
