#!/usr/bin/env node

const fs = require('fs');
const path = require('path');
const { execSync, spawn } = require('child_process');
const chalk = require('chalk');
const t = require('./commands/theme');
const update = require('./commands/update');
const { version: VERSION } = require('./package.json');

// Command modules are required where they are used, so each launch only loads what it runs.

const sleep = (ms) => new Promise(r => setTimeout(r, ms));

const ANIM_LINES = [
  `[  OK  ] Booting emtypyie-core v${VERSION} (Hot Noods)...`,
  '[  OK  ] Platform: x86_64-windows-nt detected',
  '[  OK  ] Memory: 2.1 GiB arena allocated / 16 GiB available',
  '[  OK  ] CPU: AVX2, FMA, SSE4.2, POPCNT, BMI1/2 online',
  '[  OK  ] Storage: NTFS 3.1 mounted on C:\\ (1.8 TB free)',
  '[  OK  ] Console: VT100 sequences enabled',
  '[  OK  ] Modules: shell, fetch, runtime loaded',
  '[  OK  ] Commands: 18 built-in commands registered',
  `[  OK  ] Emtypyie CLI v${VERSION} ready -- type /help`,
  '[  OK  ] Welcome back. The witches are wandering.',
];

async function playStartupAnimation() {
  const termWidth = process.stdout.columns || 80;
  const width = Math.max(40, Math.min(termWidth, Math.floor(termWidth * 0.65)));
  for (const line of ANIM_LINES) {
    process.stdout.write(line.slice(0, width).padEnd(width) + '\n');
    await sleep(6);
  }
}

const BANNER = `
___________        __                         .__                  .__  .__ 
\\_   _____/ ______/  |_ ___.__. ______ ___.__.|__| ____       ____ |  | |__|
 |    __)_ /     \\   __<   |  | \\____ <   |  ||  |/ __ \\    _/ ___\\|  | |  |
 |        \\  Y Y  \\  |  \\___  | |  |_> >___  ||  \\  ___/    \\  \\___|  |_|  |
/_______  /__|_|  /__|  / ____| |   __// ____||__|\\___  > /\\ \\___  >____/__|
        \\/      \\/      \\/      |__|   \\/             \\/  \\/     \\/ 
`;

function openUrl(label, url) {
  console.log(t.retro(`  ${label}...`));
  const opener = { win32: 'start ""', darwin: 'open' }[process.platform] || 'xdg-open';
  try {
    execSync(`${opener} "${url}"`, { stdio: 'ignore' });
    console.log(t.retroDim('  Browser opened.'));
  } catch {
    console.log(t.retroDim(`  Visit: ${url}`));
  }
}

// Commands that take a project name: fetch its metadata, then hand over to run(name, project, rl).
const PROJECT_COMMANDS = {
  info: (name, proj) => require('./commands/project').showProjectInfo(name, proj),
  get: (name, proj, rl) => require('./commands/get').install(name, proj, rl),
  flash: async (name, proj, rl) => {
    console.log();
    console.log(t.retroWarn('  Re-downloading ') + t.retroAccent(proj.name || name) + t.retroWarn('...'));
    console.log();
    await require('./commands/project').reinstall(name, proj, rl);
  },
  rm: (name) => {
    if (require('./commands/project').removeFiles(name)) {
      console.log(t.retro('  Removed ') + t.retroDim(t.getDevDir(name)));
    } else {
      console.log(t.retroDim('  No local files found for ') + t.retroAccent(name));
    }
  },
  issue: (name, proj) => openUrl(`Opening issue tracker for ${proj.name || name}`,
    `https://emtypyie.in/issues/${encodeURIComponent(name)}`),
  docs: (name, proj) => {
    const repo = proj.repo || `emtypyie/${name}`;
    const base = /^https?:/.test(repo) ? repo : `https://github.com/${repo}`;
    openUrl(`Opening docs for ${proj.name || name}`, `${base}#readme`);
  }
};

async function runProjectCommand(cmd, arg, rl) {
  const name = arg.trim().toLowerCase();
  if (!name) {
    console.log(t.retroErr(`  Specify a project: /${cmd} <project>`));
    return;
  }
  const proj = await require('./commands/fetch').fetchProject(name);
  await PROJECT_COMMANDS[cmd](name, proj, rl);
}

async function handleCommand(cmd, arg, rl) {
  const name = cmd.replace(/^\//, '').toLowerCase();

  switch (name) {
    case 'help':
      await showHelp();
      break;

    case 'version':
    case 'about':
      showAbout(name === 'version');
      break;

    case 'wiki':
      openUrl('Opening wiki.emtypyie.in', 'https://wiki.emtypyie.in');
      break;

    case 'changelog':
      openUrl('Opening changelog', 'https://github.com/emtypyie/Emtypyie.cli/releases');
      break;

    case 'get': {
      const target = arg.trim().toLowerCase();
      if (target === 'gcc' || target === 'g++') {
        await require('./commands/install-runtime').installCompiler();
      } else if (target === 'python' || target === 'py') {
        await getPython();
      } else {
        await runProjectCommand(name, arg, rl);
      }
      break;
    }

    case 'info':
    case 'flash':
    case 'rm':
    case 'issue':
    case 'docs':
      await runProjectCommand(name, arg, rl);
      break;

    case 'bakafetch':
    case 'bf':
      require('./commands/bakafetch').show();
      break;

    case 'theme':
      doTheme(arg);
      break;

    case 'new':
    case 'init':
      await require('./commands/template').handleTemplateCommand(arg.trim().split(/\s+/));
      break;

    case 'clear':
      console.clear();
      break;

    case 'update':
      await update.selfUpdate();
      break;

    case 'upgrade':
      if (await update.selfUpdate()) process.exit(0);
      break;

    case 'list':
      console.log();
      await listProjects(true);
      break;

    case 'shell':
      if (!rl) await interactive();
      break;

    case 'exit':
    case 'quit':
      console.log(t.retroDim('\n  System halted.'));
      process.exit(0);
      break;

    default: {
      // /<project> <subcommand> [args], or just /<project> to run it
      const [subcommand, ...args] = arg.trim().split(/\s+/);
      if (subcommand) {
        await require('./commands/project').handleProjectSubcommand(name, subcommand, args, rl);
      } else {
        await runProject(name);
      }
    }
  }
}

async function showHelp() {
  console.log();
  console.log(t.retroDim('  \u2503 Commands \u2503'));
  console.log();
  console.log(t.retro('  /get <project>') + t.retroDim('     install a project'));
  console.log(t.retro('  /get gcc') + t.retroDim('           auto-install GCC/G++ compiler'));
  console.log(t.retro('  /get python') + t.retroDim('        auto-install local Python (isolated)'));
  console.log(t.retro('  /flash <project>') + t.retroDim('   re-download latest version'));
  console.log(t.retro('  /info <project>') + t.retroDim('    show project details'));
  console.log(t.retro('  /rm <project>') + t.retroDim('      delete project files'));
  console.log(t.retro('  /issue <project>') + t.retroDim('   open issue tracker (emtypyie.in/issues)'));
  console.log(t.retro('  /theme <name>') + t.retroDim('       change CLI color theme'));
  console.log(t.retro('  /theme bakafetch <c>') + t.retroDim(' change bakafetch color'));
  console.log(t.retro('  /bakafetch') + t.retroDim('         system info with style'));
  console.log(t.retro('  /bf') + t.retroDim('               shortcut for /bakafetch'));
  console.log(t.retro('  /clear') + t.retroDim('              clear screen'));
  console.log(t.retro('  /update') + t.retroDim('            update emtypyie'));
  console.log(t.retro('  /upgrade') + t.retroDim('           update emtypyie (alias)'));
  console.log(t.retro('  /list') + t.retroDim('              list projects'));
  console.log(t.retro('  /docs <project>') + t.retroDim('    open project docs'));
  console.log(t.retro('  /changelog') + t.retroDim('         what\'s new'));
  console.log(t.retro('  /version') + t.retroDim('           show version'));
  console.log(t.retro('  /about') + t.retroDim('             about emtypyie'));
  console.log(t.retro('  /wiki') + t.retroDim('              open wiki.emtypyie.in'));
  console.log(t.retro('  /help') + t.retroDim('             this screen'));
  console.log(t.retro('  /exit') + t.retroDim('             quit'));
  console.log();
  console.log(t.retroDim('  \u2503 Project Subcommands \u2503'));
  console.log();
  console.log(t.retro('  /<project> --upgrade') + t.retroDim('   upgrade project to latest'));
  console.log(t.retro('  /<project> -v') + t.retroDim('              show project version'));
  console.log(t.retro('  /<project> rebuild') + t.retroDim('      re-download and verify'));
  console.log(t.retro('  /<project> verify') + t.retroDim('        check file integrity'));
  console.log(t.retro('  /<project> deps [install|update|list|check]'));
  console.log(t.retro('  /<project> info') + t.retroDim('           show detailed info'));
  console.log();
  console.log(t.retroDim('  \u2503 Templates \u2503'));
  console.log();
  console.log(t.retro('  /new <template> <name> [dir]') + t.retroDim('  create project from template'));
  console.log(t.retro('  /init <template> <name> [dir]') + t.retroDim('  alias for /new'));
  console.log(t.retro('  /new list') + t.retroDim('                 list available templates'));
  console.log();
  console.log(t.retroDim('  \u2503 Projects \u2503'));
  console.log();
  await listProjects(false);
}

async function listProjects(withHeader) {
  if (withHeader) {
    console.log(t.retroDim('  \u2503 Projects \u2503'));
    console.log();
  }
  try {
    for (const { name, version, description = '' } of await require('./commands/fetch').fetchProjectList()) {
      console.log(`  ${t.retroAccent(name.padEnd(12))}${t.retroDim(version || '?')}  ${t.retro(description)}`);
    }
  } catch {
    console.log(t.retroDim('  (Could not fetch project list)'));
  }
  console.log();
}

const WITCHES_ART = [
  '⠀⢀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀',
  '⠀⠉⠛⠛⠛⠶⠶⠦⠤⢤⣄⣀⣀⡀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀',
  '⠀⣠⣤⣤⣤⣄⣀⣀⣀⣀⡀⠀⠈⠉⠉⠙⠛⠛⠶⠶⠶⣤⡄⠀⠀⠀⠀⠀⠀⠀',
  '⠀⠀⠀⠀⠀⠀⠉⠉⠉⠉⠙⠛⠛⠛⠛⠳⠶⠶⠶⠶⣤⣤⡄⠀⠀⠀⠀⠀⠀⠀',
  '⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⣰⡟⢀⣴⠂⣠⠆⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀',
  '⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢰⡟⢀⡾⠃⣴⠏⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀',
  '⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢸⣄⠘⣧⡀⢿⡄⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀',
  '⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠙⣦⠈⢷⡄⠹⡆⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀',
  '⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠟⠀⠼⠃⠰⠇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀',
  '⠀⠀⢰⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⡆⠀⠀',
  '⠀⠀⠀⢿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡿⠀⠀⠀',
  '⠀⠀⠀⠈⢿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡿⠁⠀⠀⠀',
  '⠀⠀⠀⠀⠀⠙⠻⢿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡿⠟⠋⠀⠀⠀⠀',
  '⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠈⢉⣉⣉⣉⣉⣉⣉⡉⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀',
  '⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠈⠉⠉⠉⠉⠉⠉⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀',
];

function showAbout(withBanner) {
  console.log();
  if (withBanner) console.log(BANNER);
  console.log(t.retro(`  EMTYPYIE CLI v${VERSION}`));
  console.log(t.retroDim('  "Hot Noods"'));
  console.log();
  for (const line of WITCHES_ART) console.log(t.retroAccent(line));
  console.log();
  console.log(t.retroDim('  Release: ') + t.retroAccent('Hot Noods'));
  console.log(t.retroDim('  DESIGNED AND ENGINEERED BY  EMTYPYIE'));
  console.log(t.retroDim(`  Copyright \u00a9 ${new Date().getFullYear()} EMTYPYIE. All rights reserved.`));
  console.log();
}

async function getPython() {
  const runtime = require('./commands/install-runtime');
  if (!await runtime.ensurePython()) return;
  console.log(t.retro('  Local Python ready: ') + t.retroDim(runtime.PYTHON_DIR));
  console.log(t.retroDim(`  Version: ${runtime.PYTHON_VERSION}`));
  console.log();
}

function launch(launchPath) {
  const child = spawn(launchPath, [], { detached: true, stdio: 'ignore' });
  child.on('error', (err) => {
    console.log(t.retroErr(`  Failed to launch: ${err.message}`));
  });
  child.unref();
}

function runSync(syncPath) {
  const isBat = /\.bat$|\.cmd$/i.test(syncPath);
  if (isBat) {
    const cmd = `${process.env.COMSPEC || 'cmd.exe'} /c "${syncPath}"`;
    execSync(cmd, { stdio: 'inherit', timeout: 0 });
  } else if (/\.py$/i.test(syncPath)) {
    execSync(`"${require('./commands/install-runtime').getPythonExecutable()}" "${syncPath}"`, { stdio: 'inherit', timeout: 0 });
  } else {
    execSync(`"${syncPath}"`, { stdio: 'inherit', timeout: 0 });
  }
}

async function runProject(name) {
  const proj = await require('./commands/fetch').fetchProject(name);

  const runTarget = proj.run || proj.filename;
  if (!runTarget) {
    console.log(t.retroErr(`  Project "${name}" has no run target.`));
    return;
  }
  const runPath = path.resolve(t.getDevDir(name), runTarget);
  if (!fs.existsSync(runPath)) {
    console.log(t.retroErr(`  "${name}" not downloaded yet. Run /get ${name} first.`));
    return;
  }

  // Quick integrity check before running
  const verify = require('./commands/verify');
  const integrity = await verify.verifyProject(name, true);
  if (!integrity.ok && !integrity.error) {
    verify.showVerifyResults(integrity, name);
    console.log();
  }

  if (/\.(bat|cmd|py|sh)$/i.test(runTarget)) {
    await require('./commands/install-runtime').ensurePython();
    console.log(t.retro(`  Running ${t.retroAccent(proj.name || name)}...`));
    try { runSync(runPath); } catch (e) {
      console.log(t.retroErr(`  Project exited with error: ${e.message}`));
    }
  } else {
    console.log(t.retro(`  Launching ${t.retroAccent(proj.name || name)}...`));
    launch(runPath);
  }
}

function doTheme(arg) {
  const bakafetch = require('./commands/bakafetch');
  const parts = arg.trim().split(/\s+/);
  if (!arg) {
    console.log(t.retroDim('  Usage: ') + t.retro('/theme <name>'));
    console.log(t.retroDim('  Usage: ') + t.retro('/theme bakafetch <color>'));
    console.log(t.retroDim('  Themes: ') + t.retro(Object.keys(t.THEMES).join(', ')));
    console.log(t.retroDim('  Bakafetch colors: ') + t.retro(Object.keys(bakafetch.COLORS).join(', ')) + t.retroDim(' or hex'));
    return;
  }
  if (parts[0].toLowerCase() === 'bakafetch') {
    const color = parts.slice(1).join(' ');
    if (bakafetch.setColor(color)) {
      console.log(t.retro('  Bakafetch color set to ') + chalk.hex(bakafetch.getColor())(color));
    } else {
      console.log(t.retroErr('  Invalid color. Use: ') + t.retro(Object.keys(bakafetch.COLORS).join(', ')) + t.retroErr(' or hex like #ff8800'));
    }
    return;
  }
  const theme = arg.trim().toLowerCase();
  if (t.THEMES[theme]) {
    t.apply(theme);
    bakafetch.setColor(theme);
    console.log(t.retro('  Theme set to ') + t.retroAccent(theme));
  } else {
    console.log(t.retroErr('  Invalid theme. Use: ') + t.retro(Object.keys(t.THEMES).join(', ')));
  }
}

const COMMANDS = ['help', 'about', 'wiki', 'theme', 'info', 'get', 'flash', 'rm', 'issue', 'bakafetch', 'bf', 'clear', 'update', 'upgrade', 'list', 'docs', 'changelog', 'version', 'new', 'init', 'exit', 'quit'];

function completer(line) {
  const input = line.replace(/^\//, '');
  const hits = COMMANDS.filter(c => c.startsWith(input)).map(c => `/${c} `);
  return [hits, line];
}

async function interactive() {
  const wizard = require('./commands/wizard');
  const rl = require('readline').createInterface({
    input: process.stdin,
    output: process.stdout,
    prompt: t.retro('>> '),
    completer
  });
  let closed = false;
  rl.on('close', () => { closed = true; });

  const pendingUpdate = update.check();

  console.clear();
  if (!process.argv.includes('--no-animation') && !process.env.EMTYPYIE_NO_ANIM) {
    await playStartupAnimation();
  }
  console.log(BANNER);
  console.log(t.retro(`  EMTYPYIE CLI v${VERSION}`));
  console.log(t.retroDim('  "Hot Noods"'));
  console.log();
  console.log(t.retroDim(`
  \u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501
  `) + t.retro('"code. create. conquer."') + t.retroDim(`
  \u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501
  Type `) + t.retroAccent('/help') + t.retroDim(` for available commands.
  \u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501`));
  console.log();

  await require('./commands/install-runtime').ensurePython();

  // Non-blocking update check
  pendingUpdate.then(latest => {
    if (!latest || wizard.active) return;
    update.printNotice(latest);
    if (!closed) rl.prompt();
  });

  rl.prompt();

  rl.on('line', async (line) => {
    if (wizard.active) return;
    const input = line.trim();
    const parts = input.split(/\s+/);
    const cmd = parts[0]?.toLowerCase() || '';
    const arg = parts.slice(1).join(' ');

    if (!cmd) {
      rl.prompt();
      return;
    }

    try {
      await handleCommand(cmd, arg, rl);
    } catch (e) {
      console.log(t.retroErr(`  ${e.message}`));
    }
    rl.prompt();
  });

  rl.on('close', () => {
    console.log(t.retroDim('\n  System halted.'));
    process.exit(0);
  });
}

async function direct([first, ...rest]) {
  const cmd = first.toLowerCase();

  if (cmd === '--upgrade') {
    process.exit(await update.selfUpdate() ? 0 : 1);
  }

  // Runs alongside the command and only reaches the network once a day.
  const pendingUpdate = update.check();
  const aliases = { '-v': 'version', '--version': 'version', '-h': 'help', '--help': 'help' };
  try {
    await handleCommand(aliases[cmd] || cmd, rest.join(' '), null);
  } catch (e) {
    console.log(t.retroErr(`  ${e.message}`));
  }
  update.printNotice(await pendingUpdate);
}

process.title = 'emtypyie cli';
const args = process.argv.slice(2).filter(a => a !== '--no-animation');

(args.length ? direct(args) : interactive()).catch(e => {
  console.error(t.retroErr(`Fatal: ${e.message}`));
  process.exit(1);
});
