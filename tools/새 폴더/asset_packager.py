#!/usr/bin/env python3
"""
Asset Packager - 다중 폰트/이미지를 하나의 패키지로 생성
여러 C 파일을 선택하면 자동으로 바이너리 변환 및 파티션 맵 생성
"""

import os
import json
import struct
from typing import List, Dict
from font_parser import CFontParser

# CRC32 계산
def crc32(data: bytes) -> int:
    """CRC32 계산"""
    crc = 0xFFFFFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            if crc & 1:
                crc = (crc >> 1) ^ 0xEDB88320
            else:
                crc >>= 1
    return crc ^ 0xFFFFFFFF


class AssetPackager:
    """에셋 패키저"""

    ASSET_TYPE_FONT = 0x01
    ASSET_TYPE_IMAGE = 0x02

    def __init__(self):
        self.assets = []  # {type, name, data, file_path}

    def add_font_from_c_file(self, c_file_path: str, asset_name: str = None):
        """
        C 폰트 파일 추가
        """
        print(f"폰트 파싱 중: {c_file_path}")

        # 파싱
        font_data = CFontParser.parse_font_file(c_file_path)

        # 바이너리 변환
        binary_data = self._convert_font_to_binary(font_data)

        # 에셋 이름 (지정 안 하면 파일명 사용)
        if not asset_name:
            asset_name = os.path.splitext(os.path.basename(c_file_path))[0]
            # "Font_" 접두사 제거
            if asset_name.startswith("Font_"):
                asset_name = asset_name[5:]

        self.assets.append({
            'type': self.ASSET_TYPE_FONT,
            'name': asset_name,
            'data': binary_data,
            'file_path': c_file_path,
            'info': {
                'char_count': font_data['length'],
                'size': len(binary_data)
            }
        })

        print(f"  → {asset_name}: {len(binary_data)} bytes, {font_data['length']} chars")

    def add_image_from_c_file(self, c_file_path: str, asset_name: str = None):
        """
        C 이미지 파일 추가 (tImage 구조체)
        """
        # TODO: 이미지 파싱 구현
        pass

    def add_binary_file(self, bin_file_path: str, asset_type: int, asset_name: str):
        """
        바이너리 파일 직접 추가
        """
        with open(bin_file_path, 'rb') as f:
            data = f.read()

        self.assets.append({
            'type': asset_type,
            'name': asset_name,
            'data': data,
            'file_path': bin_file_path,
            'info': {
                'size': len(data)
            }
        })

        print(f"바이너리 추가: {asset_name} ({len(data)} bytes)")

    def create_package(self, output_dir: str):
        """
        패키지 생성
        - 각 에셋을 개별 .bin 파일로 저장
        - partition_map.json 생성 (파티션 정보)
        - package_info.json 생성 (패키지 메타데이터)
        """
        os.makedirs(output_dir, exist_ok=True)

        # 파티션 맵 생성
        partition_map = {
            'fonts': [],
            'images': []
        }

        # 각 에셋 저장
        for asset in self.assets:
            # 바이너리 파일 저장
            bin_filename = f"{asset['name']}.bin"
            bin_path = os.path.join(output_dir, bin_filename)

            with open(bin_path, 'wb') as f:
                f.write(asset['data'])

            # 체크섬 계산
            checksum = crc32(asset['data'])

            # 파티션 맵에 추가
            asset_info = {
                'name': asset['name'],
                'file': bin_filename,
                'type': asset['type'],
                'size': len(asset['data']),
                'checksum': f"0x{checksum:08X}",
                'source': asset['file_path']
            }
            asset_info.update(asset.get('info', {}))

            if asset['type'] == self.ASSET_TYPE_FONT:
                partition_map['fonts'].append(asset_info)
            else:
                partition_map['images'].append(asset_info)

        # partition_map.json 저장
        map_path = os.path.join(output_dir, 'partition_map.json')
        with open(map_path, 'w', encoding='utf-8') as f:
            json.dump(partition_map, f, indent=2, ensure_ascii=False)

        print(f"\n✓ 패키지 생성 완료: {output_dir}")
        print(f"  - 폰트: {len(partition_map['fonts'])}개")
        print(f"  - 이미지: {len(partition_map['images'])}개")
        print(f"  - 파티션 맵: partition_map.json")

        return partition_map

    def _convert_font_to_binary(self, font_data: Dict) -> bytes:
        """
        폰트 데이터를 외부 Flash 바이너리 형식으로 변환
        """
        # 1. Font Header
        num_chars = font_data['length']
        header = struct.pack('<II', num_chars, 8)  # length, chars_offset

        # 2. Character Array
        chars_array = b''
        image_offset = 8 + (num_chars * 24)  # 헤더(8) + 문자배열(24*n)

        for char in font_data['chars']:
            char_entry = struct.pack('<IIiiii',
                char['code'],
                image_offset,
                char['image_left'],
                char['image_top'],
                char['char_width'],
                char['char_height']
            )
            chars_array += char_entry
            image_offset += len(char['image']['data'])

        # 3. Image Data
        images_data = b''
        for char in font_data['chars']:
            images_data += char['image']['data']

        # 4. 전체 결합
        return header + chars_array + images_data


def main():
    """메인 함수 - 사용 예제"""
    import sys

    if len(sys.argv) < 2:
        print("Asset Packager - 다중 폰트/이미지 패키징 도구")
        print()
        print("사용법:")
        print("  python asset_packager.py <폰트1.c> <폰트2.c> ... [출력 디렉토리]")
        print()
        print("예제:")
        print("  python asset_packager.py Font_roboto_36.c Font_gulim_24.c")
        print("  python asset_packager.py Font_*.c output_dir")
        return

    # 출력 디렉토리 (마지막 인자가 디렉토리면 사용, 아니면 기본값)
    if os.path.isdir(sys.argv[-1]):
        output_dir = sys.argv[-1]
        input_files = sys.argv[1:-1]
    else:
        output_dir = "flash_package"
        input_files = sys.argv[1:]

    # 패키저 생성
    packager = AssetPackager()

    # 파일 추가
    for file_path in input_files:
        if not os.path.exists(file_path):
            print(f"경고: 파일을 찾을 수 없습니다 - {file_path}")
            continue

        # C 파일이면 폰트로 간주
        if file_path.endswith('.c') or file_path.endswith('.h'):
            packager.add_font_from_c_file(file_path)
        # .bin 파일이면 바이너리로 직접 추가
        elif file_path.endswith('.bin'):
            name = os.path.splitext(os.path.basename(file_path))[0]
            packager.add_binary_file(file_path, AssetPackager.ASSET_TYPE_FONT, name)

    # 패키지 생성
    if len(packager.assets) > 0:
        packager.create_package(output_dir)

        print("\n다음 단계:")
        print(f"1. GUI에서 '{output_dir}' 폴더의 .bin 파일들을 업로드")
        print("2. 또는 partition_map.json을 이용하여 일괄 업로드")
    else:
        print("추가된 에셋이 없습니다.")


if __name__ == "__main__":
    main()
