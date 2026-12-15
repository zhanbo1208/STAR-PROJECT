import {spawnSync} from 'node:child_process';
import {basename, dirname} from 'node:path';
import {fileURLToPath} from 'node:url';

// Keep the compiler's intermediate files in the caller's temporary directory.
export function compileCpp(source, output, strict = false) {
    const compiler = process.env.CXX || (process.env.VCToolsInstallDir ? 'cl.exe' : 'g++');
    const input = fileURLToPath(source);
    const flags = /^(cl|clang-cl)(\.exe)?$/i.test(basename(compiler))
        ? ['/nologo', '/std:c++17', '/EHsc', '/utf-8', ...(strict ? ['/W4', '/WX'] : ['/O2']), input, '/Fe:' + output]
        : ['-std=c++17', ...(strict ? ['-Wall', '-Wextra', '-Werror'] : ['-O2']), input, '-o', output];
    const result = spawnSync(compiler, flags, {cwd: dirname(output), encoding: 'utf8'});
    if (result.error?.code === 'ENOENT')
        throw Error('C++17 compiler unavailable. Set CXX or use a Visual Studio Developer PowerShell.');
    if (result.error) throw result.error;
    if (result.status !== 0) throw Error(result.stderr || result.stdout || 'C++ compilation failed');
}
