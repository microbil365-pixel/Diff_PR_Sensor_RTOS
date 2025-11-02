#!/usr/bin/env python3
"""
Asset 파서 테스트 (폰트 & 이미지)
"""

import sys
import os
import re
import struct

class SimpleFontParser:
    """C Asset 파서 - lcd-image-converter 생성 폰트/이미지 지원"""

    @staticmethod
    def detect_asset_type(file_path: str) -> str:
        """파일이 폰트인지 이미지인지 자동 구분"""
        filename = os.path.basename(file_path)

        # 1차 구분: 파일명
        if filename.startswith("Font_"):
            return 'font'
        elif filename.startswith("Img_"):
            return 'image'

        # 2차 구분: 파일 내용 (tFont 구조체 유무)
        with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
            c_code = f.read()

        if re.search(r'tFont\s+\w+\s*=', c_code):
            return 'font'
        elif re.search(r'tImage\s+\w+\s*=', c_code) and not re.search(r'tChar\s+\w+', c_code):
            return 'image'

        # 기본값: 폰트로 간주
        return 'font'

    @staticmethod
    def parse_array_data(c_code: str, array_name: str) -> bytes:
        """C 배열 데이터 추출"""
        # 배열 선언 찾기: array_name[...] = { ... };
        pattern = rf'{array_name}\s*\[FIX_ZERO_LENGTH\([^\)]+\)\]\s*=\s*\{{([^;]+)\}};'
        match = re.search(pattern, c_code, re.DOTALL)

        if not match:
            # FIX_ZERO_LENGTH 없는 경우
            pattern = rf'{array_name}\s*\[[^\]]*\]\s*=\s*\{{([^;]+)\}};'
            match = re.search(pattern, c_code, re.DOTALL)

        if not match:
            raise ValueError(f"배열 '{array_name}'을 찾을 수 없습니다")

        data_str = match.group(1)

        # 주석 제거
        data_str = re.sub(r'//.*?$', '', data_str, flags=re.MULTILINE)
        data_str = re.sub(r'/\*.*?\*/', '', data_str, flags=re.DOTALL)

        # 숫자 추출
        numbers = re.findall(r'0x[0-9A-Fa-f]+|\d+', data_str)
        return bytes([int(n, 0) for n in numbers])

    @staticmethod
    def parse_image_file(file_path: str) -> dict:
        """이미지 C 파일 파싱"""
        with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
            c_code = f.read()

        # tImage 찾기: const tImage Img_EPD = { image_data_Img_EPD, 182, 58, 8 };
        pattern = r'tImage\s+(\w+)\s*=\s*\{\s*([^,]+),\s*(\d+),\s*(\d+),\s*(\d+)\s*\};'
        match = re.search(pattern, c_code)
        if not match:
            raise ValueError("tImage 구조체를 찾을 수 없습니다")

        image_name = match.group(1)
        data_array_name = match.group(2).strip()
        width = int(match.group(3))
        height = int(match.group(4))
        data_size = int(match.group(5))

        # 이미지 데이터 배열 파싱
        image_data = SimpleFontParser.parse_array_data(c_code, data_array_name)

        return {
            'name': image_name,
            'width': width,
            'height': height,
            'data': image_data
        }

    @staticmethod
    def convert_image_to_binary(image_data: dict) -> bytes:
        """이미지 데이터를 바이너리로 변환"""
        # 헤더: width(4) + height(4)
        header = struct.pack('<II', image_data['width'], image_data['height'])

        # 이미지 데이터
        return header + image_data['data']


def test_font(font_file):
    """폰트 파일 테스트"""
    print("=" * 60)
    print("FONT TEST")
    print("=" * 60)
    print(f"File: {font_file}\n")

    asset_type = SimpleFontParser.detect_asset_type(font_file)
    print(f"Detected type: {asset_type}")

    if asset_type != 'font':
        print("ERROR: Expected font but got:", asset_type)
        return False

    print("OK - Font detected correctly\n")
    return True


def test_image(image_file):
    """이미지 파일 테스트"""
    print("=" * 60)
    print("IMAGE TEST")
    print("=" * 60)
    print(f"File: {image_file}\n")

    asset_type = SimpleFontParser.detect_asset_type(image_file)
    print(f"Detected type: {asset_type}")

    if asset_type != 'image':
        print("ERROR: Expected image but got:", asset_type)
        return False

    print("OK - Image detected correctly\n")

    # 파싱
    try:
        data = SimpleFontParser.parse_image_file(image_file)
        print(f"Image name: {data['name']}")
        print(f"Dimensions: {data['width']}x{data['height']}")
        print(f"Data size: {len(data['data'])} bytes\n")

        # 바이너리 변환
        binary = SimpleFontParser.convert_image_to_binary(data)
        print(f"Binary size: {len(binary)} bytes ({len(binary)/1024:.2f} KB)")
        print(f"Header: {struct.unpack('<II', binary[:8])}")

        print("\nOK - Image parsing succeeded!")
        return True

    except Exception as e:
        print(f"\nERROR: {e}")
        import traceback
        traceback.print_exc()
        return False


if __name__ == "__main__":
    base_path = r"C:\Work\Customer\Project\DaonTech\FW\Diff_PR_Gauge_RTOS\asset"

    font_file = os.path.join(base_path, "Font_roboto_36.c")
    image_file = os.path.join(base_path, "Img_EPD.c")

    # 폰트 테스트
    font_ok = test_font(font_file)

    print()

    # 이미지 테스트
    image_ok = test_image(image_file)

    print("\n" + "=" * 60)
    print("SUMMARY")
    print("=" * 60)
    print(f"Font test: {'PASS' if font_ok else 'FAIL'}")
    print(f"Image test: {'PASS' if image_ok else 'FAIL'}")
    print()

    if font_ok and image_ok:
        print("All tests PASSED!")
    else:
        print("Some tests FAILED!")
