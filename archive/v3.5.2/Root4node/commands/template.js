const fs = require('fs');
const path = require('path');
const { execSync } = require('child_process');
const fetch = require('./fetch');
const t = require('./theme');

const TEMPLATES = {
  'python-cli': 'Python CLI application with Click',
  'node-cli': 'Node.js CLI application with Commander',
  'rust-cli': 'Rust CLI application with Clap'
};

function listTemplates() {
  console.log();
  console.log(t.retroDim('  \u2503 Templates \u2503'));
  console.log();
  for (const [name, description] of Object.entries(TEMPLATES)) {
    console.log(`  ${t.retroAccent(name.padEnd(14))}${t.retroDim(description)}`);
  }
  console.log();
}

async function createProject(templateName, projectName, targetDir = '.') {
  const fullPath = path.resolve(targetDir, projectName);
  if (fs.existsSync(fullPath)) {
    console.log(t.retroErr(`  Directory "${projectName}" already exists.`));
    return;
  }

  let template;
  try {
    template = await fetch.fetchTemplate(templateName);
  } catch {
    console.log(t.retroErr(`  Could not fetch template "${templateName}". See /new list.`));
    return;
  }
  const vars = { name: projectName, description: template.description || '' };
  console.log(t.retro(`  Creating ${t.retroAccent(projectName)} from ${t.retroAccent(templateName)}...`));

  for (const file of template.files) {
    const filePath = path.join(fullPath, file.path);
    fs.mkdirSync(path.dirname(filePath), { recursive: true });
    fs.writeFileSync(filePath, file.content.replace(/\{\{(name|description)\}\}/g, (_, key) => vars[key]));
    if (file.executable) fs.chmodSync(filePath, 0o755);
    console.log(t.retroDim(`  Created ${file.path}`));
  }

  if (template.postCreate) {
    console.log(t.retroDim('  Running post-create script...'));
    try {
      execSync(template.postCreate, { cwd: fullPath, stdio: 'inherit', timeout: 120000 });
      console.log(t.retro('  Post-create completed.'));
    } catch (err) {
      console.log(t.retroWarn(`  Post-create had issues: ${err.message}`));
    }
  }

  console.log();
  console.log(t.retro(`  ${t.retro('✓')} Project created at ${t.retroAccent(fullPath)}`));
  console.log();
}

// /new <template> <name> [dir]. The older "/new create <template> <name>" form still works.
async function handleTemplateCommand(args) {
  if (args[0] === 'create' || args[0] === 'init') args = args.slice(1);
  const [templateName, projectName, targetDir] = args;

  if (!templateName || templateName === 'list') {
    listTemplates();
  } else if (!projectName) {
    console.log(t.retroErr('  Usage: /new <template> <project-name> [target-dir]'));
    console.log(t.retroDim(`  Templates: ${Object.keys(TEMPLATES).join(', ')}`));
  } else {
    await createProject(templateName, projectName, targetDir);
  }
}

module.exports = { handleTemplateCommand };
