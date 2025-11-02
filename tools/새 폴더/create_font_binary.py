#!/usr/bin/env python3
"""
Font to Binary Converter for W25Qxx Flash
폰트 데이터를 외부 Flash용 바이너리 파일로 변환
"""

import struct
import os
from typing import List, Tuple

# Asset Table Magic
ASSET_TABLE_MAGIC = 0x5441424C  # 'TABL'
ASSET_MAGIC = 0x41535354        # 'ASST'
ASSET_TYPE_FONT = 0x01
ASSET_TYPE_IMAGE = 0x02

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

def parse_c_font_file(c_file_path: str) -> dict:
    """
    C 폰트 헤더 파일에서 폰트 데이터 파싱
    예: Font_roboto_36.c 파일
    """
    with open(c_file_path, 'r', encoding='utf-8') as f:
        content = f.read()

    # 이 함수는 간단한 예제입니다.
    # 실제로는 C 파일을 파싱해야 하지만, 여기서는 수동으로 추출한다고 가정합니다.

    print(f"폰트 파일 파싱: {c_file_path}")
    print("주의: 이 스크립트는 예제입니다. 실제 폰트 데이터는 수동으로 추출해야 합니다.")

    return None

def create_font_binary(font_name: str, chars_data: List[dict], output_path: str):
    """
    폰트 데이터를 바이너리로 변환

    chars_data = [
        {
            'code': ord('0'),
            'char_width': 20,
            'char_height': 36,
            'image_left': 0,
            'image_top': 0,
            'bitmap': bytes([...])  # 비트맵 데이터
        },
        ...
    ]
    """

    # 1. Font Header 생성
    num_chars = len(chars_data)

    # tFont_External_Header: length(4) + chars_offset(4)
    font_header = struct.pack('<II', num_chars, 8)  # chars_offset = 8 (헤더 크기)

    # 2. Character Array 생성
    chars_array = b''
    current_image_offset = 8 + (num_chars * 24)  # 헤더(8) + 문자배열(24*n) 이후

    for char_info in chars_data:
        # tChar_External: code(4) + image_offset(4) + image_left(4) +
        #                 image_top(4) + char_width(4) + char_height(4)
        char_entry = struct.pack('<IIiiii',
            char_info['code'],
            current_image_offset,
            char_info.get('image_left', 0),
            char_info.get('image_top', 0),
            char_info['char_width'],
            char_info['char_height']
        )
        chars_array += char_entry
        current_image_offset += len(char_info['bitmap'])

    # 3. Image Data 결합
    images_data = b''
    for char_info in chars_data:
        images_data += char_info['bitmap']

    # 4. 전체 폰트 데이터
    font_data = font_header + chars_array + images_data

    # 5. 파일로 저장
    with open(output_path, 'wb') as f:
        f.write(font_data)

    print(f"✓ 폰트 바이너리 생성: {output_path}")
    print(f"  - 문자 개수: {num_chars}")
    print(f"  - 파일 크기: {len(font_data)} bytes")

    return font_data

def create_asset_table(assets: List[dict], partition_type: str, output_path: str):
    """
    Asset Table 생성

    assets = [
        {
            'name': 'roboto_36',
            'type': ASSET_TYPE_FONT,
            'offset': 0x1000,  # 파티션 내 오프셋
            'size': 12345,
            'data_path': 'roboto_36.bin'
        },
        ...
    ]
    """

    # Asset Table Header
    table_data = struct.pack('<IIII',
        ASSET_TABLE_MAGIC,
        1,  # version
        len(assets),
        0   # reserved
    )

    # Asset Headers (최대 64개)
    for asset in assets:
        # 데이터 읽어서 checksum 계산
        with open(asset['data_path'], 'rb') as f:
            data = f.read()
        checksum = crc32(data)

        # Asset Header
        name_bytes = asset['name'].encode('utf-8')[:16].ljust(16, b'\x00')

        asset_header = struct.pack('<I', ASSET_MAGIC)
        asset_header += struct.pack('<B3x', asset['type'])  # type + 3 reserved
        asset_header += name_bytes
        asset_header += struct.pack('<III',
            asset['size'],
            asset['offset'],
            checksum
        )

        table_data += asset_header

    # 나머지 엔트리는 0으로 채움
    remaining = 64 - len(assets)
    table_data += b'\x00' * (40 * remaining)  # asset_header_t = 40 bytes

    # 파일로 저장
    with open(output_path, 'wb') as f:
        f.write(table_data)

    print(f"✓ Asset Table 생성: {output_path}")
    print(f"  - 에셋 개수: {len(assets)}")
    print(f"  - 테이블 크기: {len(table_data)} bytes")

    return table_data

def create_flash_image(font_assets: List[dict], image_assets: List[dict], output_dir: str):
    """
    전체 Flash 이미지 생성
    """

    os.makedirs(output_dir, exist_ok=True)

    # 1. Font Partition Table
    font_table_path = os.path.join(output_dir, "font_table.bin")
    create_asset_table(font_assets, 'font', font_table_path)

    # 2. Image Partition Table
    image_table_path = os.path.join(output_dir, "image_table.bin")
    create_asset_table(image_assets, 'image', image_table_path)

    # 3. 전체 Flash 이미지 (4MB)
    flash_image = bytearray(4 * 1024 * 1024)  # 4MB

    # Font partition (0x000000 - 0x0FFFFF)
    with open(font_table_path, 'rb') as f:
        flash_image[0x000000:0x000000 + len(f.read())] = f.read()

    for asset in font_assets:
        with open(asset['data_path'], 'rb') as f:
            data = f.read()
            offset = 0x000000 + asset['offset']
            flash_image[offset:offset + len(data)] = data

    # Image partition (0x100000 - 0x2FFFFF)
    with open(image_table_path, 'rb') as f:
        data = f.read()
        flash_image[0x100000:0x100000 + len(data)] = data

    for asset in image_assets:
        with open(asset['data_path'], 'rb') as f:
            data = f.read()
            offset = 0x100000 + asset['offset']
            flash_image[offset:offset + len(data)] = data

    # 전체 이미지 저장
    full_image_path = os.path.join(output_dir, "flash_full.bin")
    with open(full_image_path, 'wb') as f:
        f.write(flash_image)

    print(f"\n✓ 전체 Flash 이미지 생성: {full_image_path}")
    print(f"  - 크기: 4MB")
    print(f"  - 폰트 에셋: {len(font_assets)}개")
    print(f"  - 이미지 에셋: {len(image_assets)}개")

# ============================================================================
# 사용 예제
# ============================================================================

if __name__ == "__main__":

    # 예제: Roboto 36 폰트 ('0123456789-' 문자만 포함)
    # 실제로는 Font_roboto_36.c에서 추출해야 합니다

    print("=" * 60)
    print("Font to Binary Converter")
    print("=" * 60)
    print()

    # 1. 폰트 데이터 준비 (예제)
    # 실제로는 Font_roboto_36.c 파일을 파싱해서 추출해야 합니다

    chars_example = [
        {
            'code': ord('0'),
            'char_width': 20,
            'char_height': 36,
            'bitmap': b'\x00' * ((20 + 7) // 8 * 36)  # 실제 비트맵 데이터
        },
        # ... 나머지 문자들
    ]

    # 예제로 간단한 폰트 생성
    print("주의: 이것은 예제입니다.")
    print("실제 폰트 데이터는 Font_roboto_36.c에서 추출해야 합니다.\n")

    # 2. 폰트 바이너리 생성
    # font_data = create_font_binary("roboto_36", chars_example, "roboto_36.bin")

    # 3. Asset 목록 정의
    font_assets = [
        # {
        #     'name': 'roboto_36',
        #     'type': ASSET_TYPE_FONT,
        #     'offset': 0x1000,  # 테이블 다음부터 시작
        #     'size': len(font_data),
        #     'data_path': 'roboto_36.bin'
        # }
    ]

    image_assets = [
        # 이미지 에셋도 마찬가지로 추가
    ]

    # 4. Flash 이미지 생성
    # create_flash_image(font_assets, image_assets, "flash_output")

    print("\n" + "=" * 60)
    print("완료!")
    print("=" * 60)
    print("\n다음 단계:")
    print("1. Font_roboto_36.c에서 실제 폰트 데이터 추출")
    print("2. 이 스크립트로 바이너리 파일 생성")
    print("3. Flash 프로그래머로 W25Qxx에 기록")
    print("   또는 MCU 코드에서 초기화 시 기록")
