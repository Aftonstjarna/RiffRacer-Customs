#!/usr/bin/env python3
"""Check exported loose or legacy VFS packages independently."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import tempfile
import zipfile


def digest(data):
    return hashlib.sha256(data).hexdigest()


def validate_dds(data, width=None, height=None):
    assert len(data) >= 128 and data[:4] == b'DDS '
    assert struct.unpack_from('<I', data, 4)[0] == 124
    h, w = struct.unpack_from('<II', data, 12)
    assert w > 0 and h > 0
    if width is not None:
        assert (w, h) == (width, height)
    assert struct.unpack_from('<I', data, 76)[0] == 32
    assert len(data) > 128
    fourcc = data[84:88]
    if fourcc in (b'DXT1', b'DXT3', b'DXT5'):
        levels = max(1, struct.unpack_from('<I', data, 28)[0])
        block = 8 if fourcc == b'DXT1' else 16
        expected_size = 128 + sum(
            max(1, (max(1, w >> i) + 3) // 4) * max(1, (max(1, h >> i) + 3) // 4) * block
            for i in range(levels)
        )
        assert len(data) == expected_size


def validate_asset(name, data):
    if name.endswith('.luac'):
        assert data[:12] == bytes.fromhex('1b4c75615100010404040400')
    elif name.endswith('.cfg'):
        magic, version, pool, records, roots = struct.unpack_from('<5I', data)
        assert magic == 0x46434647 and version == 3 and roots <= records
        assert len(data) == 20 + records * 32 + pool
    elif data.startswith(b'TABT'):
        payload, textures, names, length = struct.unpack_from('<4I', data, 12)
        assert struct.unpack_from('<II', data, 4) == (0xffee, 4)
        assert textures > 0 and payload == 28 + 24 * textures + names
        assert payload + length == len(data)
        for i in range(textures):
            name_offset, offset, size, width, height, _ = struct.unpack_from('<6I', data, 28 + 24 * i)
            assert name_offset < names and b'\0' in data[28 + 24 * textures + name_offset:payload]
            assert offset + size <= length
            validate_dds(data[payload + offset:payload + offset + size], width, height)
    elif data.startswith(b'DDS '):
        validate_dds(data)


def validate(folder):
    assert folder.is_dir() and not folder.is_symlink()
    metadata = json.loads((folder / 'livery-maker.json').read_text(encoding='utf-8'))
    assert isinstance(metadata, dict)
    if (folder / 'vfs.dat').exists():
        validate_legacy(folder, metadata)
        return
    tool = metadata.get('tool')
    assert tool in ('reriff-livery-maker-v1', 'reriff-livery-maker-v2')
    if tool == 'reriff-livery-maker-v2':
        assert metadata.get('format') == 'loose-v1'
    else:
        assert 'dat_sha256' not in metadata and 'zip_sha256' not in metadata
    resources = metadata['resources']
    assert isinstance(resources, list) and 0 < len(resources) < 0x3fff
    expected = {}
    for item in resources:
        assert isinstance(item, dict) and isinstance(item.get('path'), str)
        name, checksum = item['path'], item['sha256']
        assert name.isascii() and name == name.lower() and len(name) < 512
        assert all(32 <= ord(c) < 127 and c not in '\\:' for c in name)
        assert all(part not in ('', '.', '..') for part in name.split('/'))
        assert isinstance(checksum, str) and len(checksum) == 64 and all(c in '0123456789abcdef' for c in checksum)
        assert name not in expected
        expected[name] = checksum
    allowed = {'livery-maker.json', 'origin.txt', 'model-import.json', 'ATTRIBUTION.txt', 'README.txt'}
    actual = set()
    for path in folder.rglob('*'):
        assert not path.is_symlink()
        relative = path.relative_to(folder).as_posix()
        assert relative == 'assets' or relative.startswith('assets/') or relative in allowed
        if path.is_dir():
            assert relative == 'assets' or relative.startswith('assets/')
        elif relative.startswith('assets/'):
            name = relative[7:]
            assert name in expected
            data = path.read_bytes()
            assert digest(data) == expected[name]
            validate_asset(name, data)
            actual.add(name)
        else:
            assert path.is_file()
    assert actual == set(expected)
    origin = folder / 'origin.txt'
    assert origin.exists() == ('origin_sha256' in metadata)
    if origin.exists():
        assert digest(origin.read_bytes()) == metadata['origin_sha256']
    recipe = folder / 'model-import.json'
    if recipe.exists():
        assert isinstance(json.loads(recipe.read_text(encoding='utf-8')), dict)
    print('PASS loose package layout, manifest, origin, resource hashes and recognized headers')


def validate_legacy(folder, metadata):
    raw = (folder / 'vfs.dat').read_bytes()
    magic, nodes, count, strings, checksum = struct.unpack_from('<5I', raw)
    assert magic == 0x0300ffee and 0 < count < 0x3fff
    assert len(raw) == 28 + nodes * 8 + count * 28 + strings
    pool = raw[28 + nodes * 8 + count * 28:]
    seen, files = set(), {}

    def walk(index, prefix):
        while index != 0xffff:
            assert index < nodes and index not in seen
            seen.add(index)
            name, sibling, child, flags = struct.unpack_from('<4H', raw, 28 + index * 8)
            part = pool[name:pool.index(b'\0', name)].decode('ascii')
            assert part and part not in ('.', '..') and part == part.lower()
            path = prefix + part
            if flags == 0x3fff:
                walk(child, path + '/')
            else:
                assert flags < count and child == 0xffff
                files[flags] = path
            index = sibling

    walk(struct.unpack_from('<H', raw, 24)[0], '')
    assert len(seen) == nodes
    with zipfile.ZipFile(folder / 'vfs.zip') as archive:
        assert archive.testzip() is None
        entries = archive.infolist()
        assert len(entries) == count
        assert checksum == sum(i.CRC for i in entries) & 0xffffffff
        central_offset = 0
        for index, info in enumerate(entries):
            assert info.filename == files[index]
            assert struct.unpack_from('<7I', raw, 28 + nodes * 8 + index * 28) == (
                2, info.compress_type, info.compress_size, info.file_size,
                len(info.filename), info.header_offset, central_offset)
            central_offset += 46 + len(info.filename) + len(info.extra) + len(info.comment)
            batch = archive.read(info)
            expected = next((r['sha256'] for r in metadata.get('resources', []) if r['path'] == info.filename), metadata.get('batch_sha256'))
            assert hashlib.sha256(batch).hexdigest() == expected
            validate_asset(info.filename, batch)
    for name, key in [('vfs.dat', 'dat_sha256'), ('vfs.zip', 'zip_sha256')]:
        assert hashlib.sha256((folder / name).read_bytes()).hexdigest() == metadata[key]
    print('PASS independent native index, ZIP CRCs/offsets, TABT, DDS/mips and ownership hashes')


def self_test():
    with tempfile.TemporaryDirectory() as temporary:
        folder = Path(temporary) / 'full'
        asset = b'synthetic model data'
        origin = b'[mod]\nid=synthetic\n'
        (folder / 'assets' / 'graphics').mkdir(parents=True)
        (folder / 'assets' / 'graphics' / 'model.bdae').write_bytes(asset)
        (folder / 'origin.txt').write_bytes(origin)
        (folder / 'model-import.json').write_text('{}', encoding='utf-8')
        (folder / 'ATTRIBUTION.txt').write_text('Synthetic fixture', encoding='utf-8')
        metadata = {'tool': 'reriff-livery-maker-v2', 'format': 'loose-v1',
                    'origin_sha256': digest(origin), 'resources': [
                        {'path': 'graphics/model.bdae', 'sha256': digest(asset)}]}
        (folder / 'livery-maker.json').write_text(json.dumps(metadata), encoding='utf-8')
        validate(folder)

        paint_folder = Path(temporary) / 'paint'
        (paint_folder / 'assets' / 'graphics').mkdir(parents=True)
        (paint_folder / 'assets' / 'graphics' / 'decal.bin').write_bytes(asset)
        paint_metadata = {'tool': 'reriff-livery-maker-v2', 'format': 'loose-v1',
                          'resources': [{'path': 'graphics/decal.bin', 'sha256': digest(asset)}]}
        (paint_folder / 'livery-maker.json').write_text(json.dumps(paint_metadata), encoding='utf-8')
        validate(paint_folder)

        (folder / 'assets' / 'graphics' / 'model.bdae').write_bytes(b'tampered')
        try:
            validate(folder)
        except AssertionError:
            pass
        else:
            raise AssertionError('Tampered resource accepted')
        print('PASS synthetic package and tampering self-test')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', nargs='?', type=Path, help='exported package directory')
    parser.add_argument('--self-test', action='store_true', help='validate a synthetic package')
    args = parser.parse_args()
    if args.self_test:
        if args.folder:
            parser.error('choose a package directory or --self-test')
        self_test()
    elif args.folder:
        validate(args.folder)
    else:
        parser.error('a package directory or --self-test is required')


if __name__ == '__main__':
    main()
