#!/usr/bin/env python3
"""
파서 테스트
"""

import sys
import os

# FlashAssetManager에서 SimpleFontParser만 추출해서 테스트
import re
import struct

class SimpleFontParser:
    """C 폰트 파서 - lcd-image-converter 생성 폰트 지원"""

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
    def parse_tImage(c_code: str, var_name: str) -> dict:
        """tImage 구조체 파싱"""
        # tImage Font_roboto_36_0x002d = { image_data_Font_roboto_36_0x002d, 0, 0, 8};
        pattern = rf'tImage\s+{var_name}\s*=\s*\{{\s*([^,]+),\s*(\d+),\s*(\d+),\s*(\d+)\s*\}};'
        match = re.search(pattern, c_code)
        if not match:
            raise ValueError(f"tImage '{var_name}'을 찾을 수 없습니다")

        data_array_name = match.group(1).strip()
        data = SimpleFontParser.parse_array_data(c_code, data_array_name)

        return {
            'width': int(match.group(2)),
            'height': int(match.group(3)),
            'data': data
        }

    @staticmethod
    def parse_font_file(file_path: str) -> dict:
        """폰트 C 파일 전체 파싱 - inline tChar 배열 지원"""
        with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
            c_code = f.read()

        # 1. tFont 찾기: const tFont Font_roboto_36 = { 11, Font_roboto_36_array };
        pattern = r'tFont\s+(\w+)\s*=\s*\{\s*(\d+),\s*([^}]+)\}'
        match = re.search(pattern, c_code)
        if not match:
            raise ValueError("tFont 구조체를 찾을 수 없습니다")

        font_name = match.group(1)
        num_chars = int(match.group(2))
        chars_array_name = match.group(3).strip()

        print(f"폰트 이름: {font_name}")
        print(f"문자 개수: {num_chars}")
        print(f"배열 이름: {chars_array_name}")

        # 2. tChar 배열 찾기 - inline 정의
        # static const tChar Font_roboto_36_array[] = { ... };
        pattern = rf'tChar\s+{chars_array_name}\s*\[\]\s*=\s*\{{(.+?)\}};'
        match = re.search(pattern, c_code, re.DOTALL)
        if not match:
            raise ValueError(f"tChar 배열 '{chars_array_name}'을 찾을 수 없습니다")

        array_content = match.group(1)

        # #if/#else/#endif 전처리 블록 처리 - #else 블록 제거
        array_content = re.sub(r'#else.*?#endif', '#endif', array_content, flags=re.DOTALL)

        # 3. 각 tChar inline 정의 파싱
        # {0x002d, &Font_roboto_36_0x002d, 0, 0, 10, 43 },
        char_pattern = r'\{(0x[0-9A-Fa-f]+),\s*&([^,]+),\s*(-?\d+),\s*(-?\d+),\s*(\d+),\s*(\d+)\s*\}'
        char_matches = re.findall(char_pattern, array_content)

        print(f"\nFound tChar entries: {len(char_matches)}")

        chars = []
        for idx, char_match in enumerate(char_matches):
            try:
                code = int(char_match[0], 16)
                image_var = char_match[1].strip()
                image_left = int(char_match[2])
                image_top = int(char_match[3])
                char_width = int(char_match[4])
                char_height = int(char_match[5])

                print(f"\n[{idx+1}] 문자 코드: 0x{code:04X} ('{chr(code) if 32 <= code <= 126 else '?'}')")
                print(f"    이미지 변수: {image_var}")
                print(f"    크기: {char_width}x{char_height}")

                # tImage 파싱
                image = SimpleFontParser.parse_tImage(c_code, image_var)

                print(f"    비트맵 크기: {len(image['data'])} bytes")

                chars.append({
                    'code': code,
                    'image_left': image_left,
                    'image_top': image_top,
                    'char_width': char_width,
                    'char_height': char_height,
                    'image': image
                })
            except Exception as e:
                print(f"\n[{idx+1}] 파싱 실패: {e}")
                continue

        if len(chars) == 0:
            raise ValueError("파싱된 문자가 없습니다")

        print(f"\nOK - Total {len(chars)} characters parsed")
        return {'name': font_name, 'chars': chars}


if __name__ == "__main__":
    font_file = r"C:\Work\Customer\Project\DaonTech\FW\Diff_PR_Gauge_RTOS\asset\Font_roboto_36.c"

    try:
        print("=" * 60)
        print("폰트 파일 파싱 테스트")
        print("=" * 60)
        print(f"파일: {font_file}\n")

        font_data = SimpleFontParser.parse_font_file(font_file)

        print("\n" + "=" * 60)
        print("파싱 결과 요약")
        print("=" * 60)
        print(f"폰트 이름: {font_data['name']}")
        print(f"문자 개수: {len(font_data['chars'])}")

        total_size = sum(len(c['image']['data']) for c in font_data['chars'])
        print(f"총 비트맵 크기: {total_size} bytes ({total_size/1024:.2f} KB)")

        print("\n문자 목록:")
        for char in font_data['chars']:
            code = char['code']
            ch = chr(code) if 32 <= code <= 126 else f"0x{code:04X}"
            print(f"  '{ch}': {char['char_width']}x{char['char_height']}, {len(char['image']['data'])} bytes")

        print("\nOK - Parsing succeeded!")

    except Exception as e:
        print(f"\nERROR: {e}")
        import traceback
        traceback.print_exc()
