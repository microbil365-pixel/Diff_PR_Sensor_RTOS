#!/usr/bin/env python3
"""
Font C File Parser - C 폰트 파일에서 데이터 추출
font_roboto.c, font_gulim.c 등의 C 파일을 파싱하여 바이너리로 변환
"""

import re
import struct
from typing import List, Dict, Tuple

class CFontParser:
    """C 폰트 파일 파서"""

    @staticmethod
    def parse_array_data(c_code: str, array_name: str) -> bytes:
        """
        C 배열 데이터 추출
        예: const uint8_t image_data[] = {0x00, 0xFF, ...};
        """
        # 배열 선언 찾기
        pattern = rf'{array_name}\s*\[\]\s*=\s*\{{([^}}]+)\}}'
        match = re.search(pattern, c_code, re.DOTALL)

        if not match:
            raise ValueError(f"배열 '{array_name}'을 찾을 수 없습니다")

        # 숫자 추출
        data_str = match.group(1)
        numbers = re.findall(r'0x[0-9A-Fa-f]+|\d+', data_str)

        # bytes 변환
        data = bytes([int(n, 0) for n in numbers])
        return data

    @staticmethod
    def parse_tImage(c_code: str, var_name: str) -> Dict:
        """
        tImage 구조체 파싱
        예: const tImage image_char_0 = {data, 20, 36, 90};
        """
        # tImage 구조체 찾기
        pattern = rf'tImage\s+{var_name}\s*=\s*\{{\s*([^,]+),\s*(\d+),\s*(\d+),\s*(\d+)\s*\}}'
        match = re.search(pattern, c_code)

        if not match:
            raise ValueError(f"tImage '{var_name}'을 찾을 수 없습니다")

        data_array_name = match.group(1).strip()
        width = int(match.group(2))
        height = int(match.group(3))
        data_size = int(match.group(4))

        # 데이터 배열 추출
        data = CFontParser.parse_array_data(c_code, data_array_name)

        return {
            'width': width,
            'height': height,
            'data_size': data_size,
            'data': data
        }

    @staticmethod
    def parse_tChar(c_code: str, var_name: str) -> Dict:
        """
        tChar 구조체 파싱
        예: const tChar char_0 = {'0', &image_0, 0, 0, 20, 36};
        """
        # tChar 구조체 찾기 (여러 형태 지원)
        patterns = [
            # 문자 리터럴: {'0', &image, ...}
            rf"tChar\s+{var_name}\s*=\s*\{{\s*'(.)',\s*&([^,]+),\s*(-?\d+),\s*(-?\d+),\s*(\d+),\s*(\d+)\s*\}}",
            # 숫자: {48, &image, ...}
            rf"tChar\s+{var_name}\s*=\s*\{{\s*(\d+),\s*&([^,]+),\s*(-?\d+),\s*(-?\d+),\s*(\d+),\s*(\d+)\s*\}}"
        ]

        for pattern in patterns:
            match = re.search(pattern, c_code)
            if match:
                break

        if not match:
            raise ValueError(f"tChar '{var_name}'을 찾을 수 없습니다")

        code_str = match.group(1)
        if len(code_str) == 1:
            code = ord(code_str)
        else:
            code = int(code_str)

        image_name = match.group(2).strip()
        image_left = int(match.group(3))
        image_top = int(match.group(4))
        char_width = int(match.group(5))
        char_height = int(match.group(6))

        # 이미지 파싱
        image = CFontParser.parse_tImage(c_code, image_name)

        return {
            'code': code,
            'image_left': image_left,
            'image_top': image_top,
            'char_width': char_width,
            'char_height': char_height,
            'image': image
        }

    @staticmethod
    def parse_tFont(c_code: str, font_var_name: str = None) -> Dict:
        """
        tFont 구조체 파싱
        예: const tFont Font_roboto_36 = {11, chars_roboto_36};
        """
        # font_var_name이 없으면 자동 검색
        if not font_var_name:
            # "const tFont Font_XXX" 패턴 찾기
            pattern = r'tFont\s+(\w+)\s*='
            match = re.search(pattern, c_code)
            if match:
                font_var_name = match.group(1)
            else:
                raise ValueError("tFont 변수를 찾을 수 없습니다")

        # tFont 구조체 찾기
        pattern = rf'tFont\s+{font_var_name}\s*=\s*\{{\s*(\d+),\s*([^}}]+)\}}'
        match = re.search(pattern, c_code)

        if not match:
            raise ValueError(f"tFont '{font_var_name}'을 찾을 수 없습니다")

        length = int(match.group(1))
        chars_array_name = match.group(2).strip()

        # 문자 배열 찾기
        # const tChar chars[] = {char_0, char_1, ...};
        pattern = rf'{chars_array_name}\s*\[\]\s*=\s*\{{([^}}]+)\}}'
        match = re.search(pattern, c_code, re.DOTALL)

        if not match:
            raise ValueError(f"문자 배열 '{chars_array_name}'을 찾을 수 없습니다")

        # 문자 변수 이름 추출
        char_vars = re.findall(r'\w+', match.group(1))

        # 각 문자 파싱
        chars = []
        for char_var in char_vars:
            try:
                char_data = CFontParser.parse_tChar(c_code, char_var)
                chars.append(char_data)
            except ValueError as e:
                print(f"경고: {char_var} 파싱 실패 - {e}")
                continue

        return {
            'name': font_var_name,
            'length': len(chars),
            'chars': chars
        }

    @staticmethod
    def parse_font_file(file_path: str) -> Dict:
        """
        폰트 C 파일 전체 파싱
        """
        with open(file_path, 'r', encoding='utf-8', errors='ignore') as f:
            c_code = f.read()

        return CFontParser.parse_tFont(c_code)


def test_parser():
    """파서 테스트"""
    # 간단한 예제 코드
    test_code = """
    const uint8_t image_data_0[] = {0x00, 0xFF, 0xAA};

    const tImage image_0 = {
        image_data_0,
        8,
        8,
        8
    };

    const tChar char_0 = {
        '0',
        &image_0,
        0,
        0,
        8,
        8
    };

    const tChar chars[] = {
        char_0
    };

    const tFont Font_test = {
        1,
        chars
    };
    """

    font = CFontParser.parse_tFont(test_code, "Font_test")
    print(f"폰트 이름: {font['name']}")
    print(f"문자 개수: {font['length']}")
    print(f"첫 문자 코드: {font['chars'][0]['code']}")


if __name__ == "__main__":
    test_parser()
    print("\n파서 테스트 완료!")
    print("\n사용법:")
    print("  from font_parser import CFontParser")
    print("  font = CFontParser.parse_font_file('Font_roboto_36.c')")
