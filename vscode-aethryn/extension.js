'use strict';

const vscode = require('vscode');
const path = require('path');
const fs = require('fs');

function configuration() {
    return vscode.workspace.getConfiguration('aethryn');
}

function workspaceFolderPath() {
    const folders = vscode.workspace.workspaceFolders;
    return folders && folders.length > 0 ? folders[0].uri.fsPath : undefined;
}

function expandVariables(value) {
    if (!value) return value;
    const folder = workspaceFolderPath() || '';
    return value
        .replace(/\$\{workspaceFolder\}/g, folder)
        .replace(/\$\{workspaceRoot\}/g, folder)
        .replace(/\$\{env:([^}]+)\}/g, (_, name) => process.env[name] || '');
}

function isExecutableFile(candidate) {
    try {
        if (!fs.statSync(candidate).isFile()) return false;
        fs.accessSync(candidate, fs.constants.X_OK);
        return true;
    } catch {
        return false;
    }
}

function executable() {
    const configured = expandVariables(configuration().get('executable', ''));
    if (configured) {
        // An explicitly configured path (absolute or with a separator) is used as-is.
        if (configured.includes('/') || configured.includes('\\') || path.isAbsolute(configured)) {
            return configured;
        }
        if (configured !== 'aethryn') {
            return configured;
        }
    }

    const folder = workspaceFolderPath();
    if (folder) {
        const candidates = process.platform === 'win32'
            ? [
                path.join(folder, 'build', 'Release', 'aethryn.exe'),
                path.join(folder, 'build', 'Debug', 'aethryn.exe'),
                path.join(folder, 'build', 'aethryn.exe'),
                path.join(folder, 'aethryn.exe'),
            ]
            : [
                path.join(folder, 'build', 'aethryn'),
                path.join(folder, 'aethryn'),
            ];
        for (const candidate of candidates) {
            if (isExecutableFile(candidate)) {
                return candidate;
            }
        }
    }

    // Fall back to the PATH.
    return configured || 'aethryn';
}

function extraRunArgs() {
    const value = configuration().get('extraRunArgs', []);
    return Array.isArray(value) ? value : [];
}

function quote(value) {
    if (/[\s"]/g.test(value)) {
        return '"' + value.replace(/"/g, '\\"') + '"';
    }
    return value;
}

function getEditor(showError = true) {
    const editor = vscode.window.activeTextEditor;
    if (!editor || editor.document.languageId !== 'aethryn' || editor.document.uri.scheme !== 'file') {
        if (showError) {
            vscode.window.showErrorMessage('Откройте .ae-файл AETHRYN, чтобы выполнить команду.');
        }
        return undefined;
    }
    return editor;
}

function getAeFile(showError = true) {
    const editor = getEditor(showError);
    return editor ? editor.document.uri.fsPath : undefined;
}

function aethrynTerminal() {
    let terminal = vscode.window.terminals.find((item) => item.name === 'AETHRYN');
    if (!terminal) {
        const folder = vscode.workspace.workspaceFolders && vscode.workspace.workspaceFolders[0];
        terminal = vscode.window.createTerminal({
            name: 'AETHRYN',
            cwd: folder ? folder.uri.fsPath : undefined,
        });
    }
    terminal.show(true);
    return terminal;
}

function sendCommand(args) {
    const command = [executable(), ...args].map(quote).join(' ');
    aethrynTerminal().sendText(command);
}

async function saveEditor(editor) {
    if (editor && editor.document.isDirty) {
        await editor.document.save();
    }
}

async function commandRun() {
    const editor = getEditor();
    if (!editor) return;
    await saveEditor(editor);
    const file = editor.document.uri.fsPath;
    sendCommand(['run', file, ...extraRunArgs()]);
}

async function commandCheck() {
    const editor = getEditor();
    if (!editor) return;
    await saveEditor(editor);
    sendCommand(['check', editor.document.uri.fsPath]);
}

async function commandBuild() {
    const editor = getEditor();
    if (!editor) return;
    await saveEditor(editor);

    const file = editor.document.uri.fsPath;
    const stem = path.basename(file, path.extname(file));
    const extension = process.platform === 'win32' ? '.exe' : '';
    const defaultOutput = path.join(path.dirname(file), 'build', stem + extension);

    const output = await vscode.window.showInputBox({
        prompt: 'Куда собрать standalone-приложение?',
        value: defaultOutput,
        valueSelection: [defaultOutput.length - path.basename(defaultOutput).length, defaultOutput.length],
        validateInput: (value) => (value.trim().length === 0 ? 'Укажите путь к результату.' : undefined),
    });
    if (!output) return;

    sendCommand(['build', file, '-o', output, '--copy-assets']);
}

function createTask(definition) {
    const command = definition.command || 'run';
    const file = definition.file || '${file}';
    const args = [command, file];

    if (command === 'build') {
        args.push('-o', definition.output || 'build/game', '--copy-assets');
    } else if (command === 'run') {
        args.push(...extraRunArgs());
    }

    const task = new vscode.Task(
        definition,
        vscode.TaskScope.Workspace,
        `Aethryn: ${command}`,
        'aethryn',
        new vscode.ShellExecution(executable(), args)
    );
    task.problemMatchers = [];
    if (command === 'build') {
        task.group = vscode.TaskGroup.Build;
    }
    return task;
}

class AethrynTaskProvider {
    provideTasks() {
        const file = getAeFile(false) || '${file}';
        return [
            createTask({ type: 'aethryn', command: 'run', file }),
            createTask({ type: 'aethryn', command: 'check', file }),
        ];
    }

    resolveTask(task) {
        if (!task || !task.definition || task.definition.type !== 'aethryn') {
            return undefined;
        }
        return createTask(task.definition);
    }
}

function activate(context) {
    context.subscriptions.push(
        vscode.commands.registerCommand('aethryn.run', commandRun),
        vscode.commands.registerCommand('aethryn.check', commandCheck),
        vscode.commands.registerCommand('aethryn.build', commandBuild),
        vscode.tasks.registerTaskProvider('aethryn', new AethrynTaskProvider())
    );
}

function deactivate() {}

module.exports = {
    activate,
    deactivate,
};
