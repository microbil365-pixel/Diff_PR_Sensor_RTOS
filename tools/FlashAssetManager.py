#!/usr/bin/env python3
"""
Flash Asset Manager - 올인원 통합 툴
C 파일 선택 → 자동 변환 → MCU 업로드까지 한 번에!
"""

import serial
import serial.tools.list_ports
import struct
import time
import os
import re
import tkinter as tk
from tkinter import ttk, filedialog, messagebox
import threading


# ============================================================================
# CRC32 계산
# ============================================================================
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


# ============================================================================
# 프로토콜 정의
# ============================================================================
FLASH_UPLOAD_MAGIC = 0x464C5348  # 'FLSH'
FLASH_UPLOAD_VERSION = 0x0001

CMD_PING = 0x01
CMD_GET_INFO = 0x02
CMD_ERASE_PARTITION = 0x03
CMD_WRITE_ASSET = 0x04
CMD_VERIFY_ASSET = 0x05
CMD_LIST_ASSETS = 0x06
CMD_RESET_MCU = 0xFF

RESP_OK = 0x00
RESP_ERROR = 0x01
RESP_CHECKSUM_ERROR = 0x05

ASSET_TYPE_FONT = 0x01
ASSET_TYPE_IMAGE = 0x02


# ============================================================================
# C Asset 파서 (폰트 & 이미지 자동 구분)
# ============================================================================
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

        # 2. tChar 배열 찾기 - inline 정의
        # static const tChar Font_roboto_36_array[] = { ... };
        pattern = rf'tChar\s+{chars_array_name}\s*\[\]\s*=\s*\{{(.+?)\}};'
        match = re.search(pattern, c_code, re.DOTALL)
        if not match:
            raise ValueError(f"tChar 배열 '{chars_array_name}'을 찾을 수 없습니다")

        array_content = match.group(1)

        # #if/#else/#endif 전처리 블록 처리 - #else 블록 제거
        # #if (0x0 == 0x0) 블록은 유지, #else 블록은 제거
        array_content = re.sub(r'#else.*?#endif', '#endif', array_content, flags=re.DOTALL)

        # 3. 각 tChar inline 정의 파싱
        # {0x002d, &Font_roboto_36_0x002d, 0, 0, 10, 43 },
        char_pattern = r'\{(0x[0-9A-Fa-f]+),\s*&([^,]+),\s*(-?\d+),\s*(-?\d+),\s*(\d+),\s*(\d+)\s*\}'
        char_matches = re.findall(char_pattern, array_content)

        chars = []
        for char_match in char_matches:
            try:
                code = int(char_match[0], 16)
                image_var = char_match[1].strip()
                image_left = int(char_match[2])
                image_top = int(char_match[3])
                char_width = int(char_match[4])
                char_height = int(char_match[5])

                # tImage 파싱
                image = SimpleFontParser.parse_tImage(c_code, image_var)

                chars.append({
                    'code': code,
                    'image_left': image_left,
                    'image_top': image_top,
                    'char_width': char_width,
                    'char_height': char_height,
                    'image': image
                })
            except Exception as e:
                # 파싱 실패한 문자는 건너뜀
                continue

        if len(chars) == 0:
            raise ValueError("파싱된 문자가 없습니다")

        return {'name': font_name, 'chars': chars}

    @staticmethod
    def convert_image_to_binary(image_data: dict) -> bytes:
        """이미지 데이터를 바이너리로 변환"""
        # 헤더: width(4) + height(4)
        header = struct.pack('<II', image_data['width'], image_data['height'])

        # 이미지 데이터
        return header + image_data['data']

    @staticmethod
    def convert_font_to_binary(font_data: dict) -> bytes:
        """폰트 데이터를 바이너리로 변환"""
        num_chars = len(font_data['chars'])
        header = struct.pack('<II', num_chars, 8)

        chars_array = b''
        image_offset = 8 + (num_chars * 24)

        for char in font_data['chars']:
            chars_array += struct.pack('<IIiiii',
                char['code'], image_offset,
                char['image_left'], char['image_top'],
                char['char_width'], char['char_height'])
            image_offset += len(char['image']['data'])

        images_data = b''.join(char['image']['data'] for char in font_data['chars'])

        return header + chars_array + images_data


# ============================================================================
# 프로토콜
# ============================================================================
class FlashProtocol:
    """Flash 업로더 프로토콜"""

    def __init__(self, serial_port):
        self.ser = serial_port

    def send_packet(self, cmd, data=b''):
        header = struct.pack('<IHBBI',
                            FLASH_UPLOAD_MAGIC, FLASH_UPLOAD_VERSION,
                            cmd, 0, len(data), crc32(data) if data else 0)
        self.ser.write(header)
        if data:
            self.ser.write(data)

    def receive_response(self, timeout=5.0):
        start_time = time.time()
        header_data = b''

        while len(header_data) < 16:
            if time.time() - start_time > timeout:
                raise TimeoutError("응답 시간 초과")
            chunk = self.ser.read(16 - len(header_data))
            header_data += chunk

        magic, version, resp_code, reserved, data_len, checksum = struct.unpack('<IHBBI', header_data)

        if magic != FLASH_UPLOAD_MAGIC:
            raise ValueError(f"잘못된 Magic: 0x{magic:08X}")

        resp_data = b''
        if data_len > 0:
            while len(resp_data) < data_len:
                if time.time() - start_time > timeout:
                    raise TimeoutError("응답 데이터 시간 초과")
                chunk = self.ser.read(data_len - len(resp_data))
                resp_data += chunk

            if crc32(resp_data) != checksum:
                raise ValueError("체크섬 오류")

        return resp_code, resp_data

    def ping(self):
        self.send_packet(CMD_PING)
        resp_code, _ = self.receive_response()
        return resp_code == RESP_OK

    def get_info(self):
        self.send_packet(CMD_GET_INFO)
        resp_code, data = self.receive_response()
        if resp_code != RESP_OK:
            raise Exception(f"정보 조회 실패: {resp_code}")

        flash_size, flash_id, font_count, image_count, font_free, image_free = struct.unpack('<6I', data)
        return {
            'flash_size': flash_size,
            'flash_id': flash_id,
            'font_count': font_count,
            'image_count': image_count,
            'font_free': font_free,
            'image_free': image_free
        }

    def erase_partition(self, partition_type):
        data = struct.pack('<B', partition_type)
        self.send_packet(CMD_ERASE_PARTITION, data)
        resp_code, _ = self.receive_response()
        return resp_code == RESP_OK

    def write_asset(self, asset_type, name, asset_data):
        name_bytes = name.encode('utf-8')[:16].ljust(16, b'\x00')
        req_data = struct.pack('<B3x', asset_type)
        req_data += name_bytes
        req_data += struct.pack('<I', len(asset_data))
        req_data += asset_data

        self.send_packet(CMD_WRITE_ASSET, req_data)
        resp_code, _ = self.receive_response(timeout=30.0)
        return resp_code == RESP_OK

    def verify_asset(self, asset_type, name):
        name_bytes = name.encode('utf-8')[:16].ljust(16, b'\x00')
        data = struct.pack('<B', asset_type) + name_bytes
        self.send_packet(CMD_VERIFY_ASSET, data)
        resp_code, _ = self.receive_response()
        return resp_code == RESP_OK


# ============================================================================
# 메인 GUI
# ============================================================================
class FlashAssetManager:
    """올인원 Flash Asset Manager"""

    def __init__(self, root):
        self.root = root
        self.root.title("Flash Asset Manager - 올인원 도구 V1.0")
        self.root.geometry("1000x750")

        self.ser = None
        self.protocol = None
        self.assets = []  # {file_path, name, type, binary_data, status}

        self.create_widgets()
        self.update_port_list()

    def create_widgets(self):
        """UI 생성"""

        # ===== 메뉴바 =====
        menubar = tk.Menu(self.root)
        self.root.config(menu=menubar)

        # Help 메뉴
        help_menu = tk.Menu(menubar, tearoff=0)
        menubar.add_cascade(label="Help", menu=help_menu)
        help_menu.add_command(label="사용 설명서", command=self.show_help)
        help_menu.add_separator()
        help_menu.add_command(label="프로그램 정보", command=self.show_about)

        # ===== 1단계: C 파일 선택 =====
        frame_files = ttk.LabelFrame(self.root, text="1단계: C 파일 선택", padding=10)
        frame_files.pack(fill=tk.BOTH, expand=True, padx=10, pady=5)

        btn_frame = ttk.Frame(frame_files)
        btn_frame.pack(fill=tk.X, pady=5)

        ttk.Button(btn_frame, text="C 파일 추가", command=self.add_files).pack(side=tk.LEFT, padx=5)
        ttk.Button(btn_frame, text="선택 제거", command=self.remove_selected).pack(side=tk.LEFT, padx=5)
        ttk.Button(btn_frame, text="모두 제거", command=self.clear_all).pack(side=tk.LEFT, padx=5)

        # 파일 목록
        columns = ('파일명', '이름', '타입', '크기', '상태')
        self.tree_files = ttk.Treeview(frame_files, columns=columns, show='headings', height=6)

        for col in columns:
            self.tree_files.heading(col, text=col)
            if col == '파일명':
                self.tree_files.column(col, width=300)
            elif col == '이름':
                self.tree_files.column(col, width=150)
            else:
                self.tree_files.column(col, width=100)

        self.tree_files.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)

        scrollbar = ttk.Scrollbar(frame_files, orient=tk.VERTICAL, command=self.tree_files.yview)
        scrollbar.pack(side=tk.RIGHT, fill=tk.Y)
        self.tree_files.configure(yscrollcommand=scrollbar.set)

        # ===== 2단계: 바이너리 변환 =====
        frame_convert = ttk.LabelFrame(self.root, text="2단계: 바이너리 변환", padding=10)
        frame_convert.pack(fill=tk.X, padx=10, pady=5)

        ttk.Button(frame_convert, text="선택 파일 변환", command=self.convert_files).pack(side=tk.LEFT, padx=5)
        ttk.Label(frame_convert, text="변환 상태:").pack(side=tk.LEFT, padx=10)
        self.lbl_convert = ttk.Label(frame_convert, text="대기 중", foreground="gray")
        self.lbl_convert.pack(side=tk.LEFT)

        # ===== 3단계: MCU 연결 & 업로드 =====
        frame_upload = ttk.LabelFrame(self.root, text="3단계: MCU 연결 & 업로드", padding=10)
        frame_upload.pack(fill=tk.X, padx=10, pady=5)

        # 연결
        conn_frame = ttk.Frame(frame_upload)
        conn_frame.pack(fill=tk.X, pady=5)

        ttk.Label(conn_frame, text="포트:").pack(side=tk.LEFT)
        self.port_combo = ttk.Combobox(conn_frame, width=15, state='readonly')
        self.port_combo.pack(side=tk.LEFT, padx=5)

        ttk.Label(conn_frame, text="통신속도:").pack(side=tk.LEFT, padx=(10, 0))
        self.baud_combo = ttk.Combobox(conn_frame, width=10, state='readonly')
        self.baud_combo['values'] = [9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600]
        self.baud_combo.current(4)  # 115200 기본값
        self.baud_combo.pack(side=tk.LEFT, padx=5)

        ttk.Button(conn_frame, text="새로고침", command=self.update_port_list).pack(side=tk.LEFT, padx=5)
        self.btn_connect = ttk.Button(conn_frame, text="연결", command=self.connect)
        self.btn_connect.pack(side=tk.LEFT, padx=5)

        self.lbl_conn = ttk.Label(conn_frame, text="연결 안 됨", foreground="red")
        self.lbl_conn.pack(side=tk.LEFT, padx=10)

        # Flash 정보
        self.txt_info = tk.Text(frame_upload, height=2, state='disabled')
        self.txt_info.pack(fill=tk.X, pady=5)

        # 버튼
        btn_frame2 = ttk.Frame(frame_upload)
        btn_frame2.pack(fill=tk.X, pady=5)

        ttk.Button(btn_frame2, text="폰트 파티션 지우기",
                  command=lambda: self.erase_partition(ASSET_TYPE_FONT)).pack(side=tk.LEFT, padx=5)
        ttk.Button(btn_frame2, text="변환된 항목 업로드", command=self.upload_all).pack(side=tk.LEFT, padx=5)
        ttk.Button(btn_frame2, text="전체 검증", command=self.verify_all).pack(side=tk.LEFT, padx=5)

        # ===== 진행률 & 로그 =====
        frame_progress = ttk.Frame(self.root, padding=10)
        frame_progress.pack(fill=tk.X, padx=10)

        ttk.Label(frame_progress, text="진행률:").pack(side=tk.LEFT)
        self.progress = ttk.Progressbar(frame_progress, mode='determinate')
        self.progress.pack(side=tk.LEFT, fill=tk.X, expand=True, padx=5)

        frame_log = ttk.LabelFrame(self.root, text="로그", padding=10)
        frame_log.pack(fill=tk.BOTH, expand=True, padx=10, pady=5)

        self.txt_log = tk.Text(frame_log, height=10, state='disabled')
        self.txt_log.pack(fill=tk.BOTH, expand=True)

    def log(self, message):
        """로그 출력"""
        self.txt_log.config(state='normal')
        self.txt_log.insert(tk.END, f"[{time.strftime('%H:%M:%S')}] {message}\n")
        self.txt_log.see(tk.END)
        self.txt_log.config(state='disabled')

    def update_port_list(self):
        """포트 목록 업데이트"""
        ports = [port.device for port in serial.tools.list_ports.comports()]
        self.port_combo['values'] = ports
        if ports:
            self.port_combo.current(0)

    def add_files(self):
        """C 파일 추가"""
        files = filedialog.askopenfilenames(
            title="C Asset 파일 선택 (폰트/이미지)",
            filetypes=[("C files", "*.c"), ("Header files", "*.h"), ("All files", "*.*")]
        )

        for file_path in files:
            # 중복 체크
            if any(asset['file_path'] == file_path for asset in self.assets):
                continue

            # 자동 타입 구분
            asset_type_str = SimpleFontParser.detect_asset_type(file_path)

            # 에셋 이름 추출
            name = os.path.splitext(os.path.basename(file_path))[0]
            if name.startswith("Font_"):
                name = name[5:]
            elif name.startswith("Img_"):
                name = name[4:]

            # 타입 변환
            if asset_type_str == 'font':
                asset_type = ASSET_TYPE_FONT
                type_name = '폰트'
            else:
                asset_type = ASSET_TYPE_IMAGE
                type_name = '이미지'

            # 목록에 추가
            self.assets.append({
                'file_path': file_path,
                'name': name,
                'type': asset_type,
                'binary_data': None,
                'status': '대기'
            })

            self.tree_files.insert('', tk.END,
                                  values=(os.path.basename(file_path), name, type_name, '-', '대기'))

        self.log(f"{len(files)}개 파일 추가됨")

    def remove_selected(self):
        """선택 항목 제거"""
        selected = self.tree_files.selection()
        for item in selected:
            idx = self.tree_files.index(item)
            self.assets.pop(idx)
            self.tree_files.delete(item)

    def clear_all(self):
        """모두 제거"""
        self.assets.clear()
        for item in self.tree_files.get_children():
            self.tree_files.delete(item)
        self.log("모든 파일 제거됨")

    def convert_files(self):
        """선택 파일 바이너리 변환"""
        if not self.assets:
            messagebox.showwarning("경고", "먼저 C 파일을 추가하세요")
            return

        self.lbl_convert.config(text="변환 중...", foreground="orange")
        self.log("=== 바이너리 변환 시작 ===")

        success = 0
        for idx, asset in enumerate(self.assets):
            try:
                # 타입에 따라 파싱 & 변환
                if asset['type'] == ASSET_TYPE_FONT:
                    # 폰트 파싱
                    data = SimpleFontParser.parse_font_file(asset['file_path'])
                    # 폰트 바이너리 변환
                    binary = SimpleFontParser.convert_font_to_binary(data)
                    # 로그
                    info_str = f"{len(binary)} bytes, {len(data['chars'])} chars"
                else:
                    # 이미지 파싱
                    data = SimpleFontParser.parse_image_file(asset['file_path'])
                    # 이미지 바이너리 변환
                    binary = SimpleFontParser.convert_image_to_binary(data)
                    # 로그
                    info_str = f"{len(binary)} bytes, {data['width']}x{data['height']}"

                # 저장
                asset['binary_data'] = binary
                asset['status'] = '✓ 완료'

                # 트리뷰 업데이트
                item = self.tree_files.get_children()[idx]
                self.tree_files.set(item, '크기', f"{len(binary) / 1024:.1f} KB")
                self.tree_files.set(item, '상태', '✓ 완료')

                success += 1
                self.log(f"✓ {asset['name']}: {info_str}")

            except Exception as e:
                asset['status'] = f'✗ 오류'
                item = self.tree_files.get_children()[idx]
                self.tree_files.set(item, '상태', '✗ 오류')
                self.log(f"✗ {asset['name']}: {str(e)[:50]}")

        self.lbl_convert.config(text=f"완료: {success}/{len(self.assets)}", foreground="green")
        self.log(f"=== 변환 완료: {success}/{len(self.assets)} ===")

        if success > 0:
            messagebox.showinfo("완료", f"{success}개 파일 변환 완료")

    def connect(self):
        """MCU 연결"""
        if self.ser and self.ser.is_open:
            self.ser.close()
            self.ser = None
            self.protocol = None
            self.lbl_conn.config(text="연결 안 됨", foreground="red")
            self.btn_connect.config(text="연결")
            self.log("연결 해제")
            return

        port = self.port_combo.get()
        if not port:
            messagebox.showerror("오류", "포트를 선택하세요")
            return

        baud_rate = int(self.baud_combo.get())

        try:
            self.ser = serial.Serial(port, baud_rate, timeout=1)
            self.protocol = FlashProtocol(self.ser)

            if self.protocol.ping():
                self.lbl_conn.config(text="연결됨", foreground="green")
                self.btn_connect.config(text="연결 해제")
                self.log(f"연결 성공: {port} @ {baud_rate} bps")
                self.get_flash_info()
            else:
                raise Exception("PING 실패")

        except Exception as e:
            if self.ser:
                self.ser.close()
            self.ser = None
            self.protocol = None
            messagebox.showerror("연결 오류", str(e))
            self.log(f"연결 실패: {e}")

    def get_flash_info(self):
        """Flash 정보 조회"""
        if not self.protocol:
            return

        try:
            info = self.protocol.get_info()

            text = f"Flash: {info['flash_size'] / 1024 / 1024:.1f} MB (0x{info['flash_id']:06X})  |  "
            text += f"폰트: {info['font_count']}개 (여유: {info['font_free'] / 1024:.1f} KB)  |  "
            text += f"이미지: {info['image_count']}개 (여유: {info['image_free'] / 1024:.1f} KB)"

            self.txt_info.config(state='normal')
            self.txt_info.delete('1.0', tk.END)
            self.txt_info.insert('1.0', text)
            self.txt_info.config(state='disabled')

        except Exception as e:
            self.log(f"정보 조회 실패: {e}")

    def erase_partition(self, partition_type):
        """파티션 지우기"""
        if not self.protocol:
            messagebox.showerror("오류", "먼저 MCU에 연결하세요")
            return

        if not messagebox.askyesno("확인", "폰트 파티션을 지우시겠습니까?"):
            return

        try:
            if self.protocol.erase_partition(partition_type):
                messagebox.showinfo("성공", "파티션 지우기 완료")
                self.log("폰트 파티션 지우기 완료")
                self.get_flash_info()
            else:
                messagebox.showerror("오류", "파티션 지우기 실패")

        except Exception as e:
            messagebox.showerror("오류", str(e))

    def upload_all(self):
        """변환된 항목 업로드"""
        if not self.protocol:
            messagebox.showerror("오류", "먼저 MCU에 연결하세요")
            return

        # 변환된 항목 필터
        to_upload = [a for a in self.assets if a['binary_data'] is not None]

        if not to_upload:
            messagebox.showwarning("경고", "먼저 파일을 변환하세요")
            return

        self.log("=== 업로드 시작 ===")

        success = 0
        total = len(to_upload)

        for idx, asset in enumerate(to_upload):
            # 진행률
            self.progress['value'] = (idx / total) * 100
            self.root.update()

            # 업로드
            try:
                if self.protocol.write_asset(asset['type'], asset['name'], asset['binary_data']):
                    # 검증
                    if self.protocol.verify_asset(asset['type'], asset['name']):
                        # 트리뷰 업데이트
                        tree_idx = self.assets.index(asset)
                        item = self.tree_files.get_children()[tree_idx]
                        self.tree_files.set(item, '상태', '✓ 업로드됨')

                        success += 1
                        self.log(f"✓ {asset['name']} 업로드 성공")
                    else:
                        item = self.tree_files.get_children()[tree_idx]
                        self.tree_files.set(item, '상태', '✗ 검증 실패')
                        self.log(f"✗ {asset['name']} 검증 실패")
                else:
                    tree_idx = self.assets.index(asset)
                    item = self.tree_files.get_children()[tree_idx]
                    self.tree_files.set(item, '상태', '✗ 업로드 실패')
                    self.log(f"✗ {asset['name']} 업로드 실패")

            except Exception as e:
                self.log(f"✗ {asset['name']} 오류: {e}")

        self.progress['value'] = 100
        messagebox.showinfo("완료", f"{success}/{total}개 업로드 완료")
        self.log(f"=== 업로드 완료: {success}/{total} ===")
        self.get_flash_info()

    def verify_all(self):
        """전체 검증"""
        if not self.protocol:
            messagebox.showerror("오류", "먼저 MCU에 연결하세요")
            return

        success = 0
        total = 0

        for asset in self.assets:
            if asset['binary_data'] is None:
                continue

            total += 1
            try:
                if self.protocol.verify_asset(asset['type'], asset['name']):
                    success += 1
                    self.log(f"✓ {asset['name']} 검증 성공")
                else:
                    self.log(f"✗ {asset['name']} 검증 실패")
            except:
                self.log(f"✗ {asset['name']} 검증 오류")

        if total > 0:
            messagebox.showinfo("검증 완료", f"{success}/{total}개 검증 성공")

    def show_help(self):
        """도움말 표시"""
        help_file = os.path.join(os.path.dirname(__file__), "FlashAssetManager_Help.md")

        if not os.path.exists(help_file):
            messagebox.showwarning("도움말 없음",
                f"도움말 파일을 찾을 수 없습니다.\n{help_file}")
            return

        # 새 창 생성
        help_window = tk.Toplevel(self.root)
        help_window.title("Flash Asset Manager - 사용 설명서")
        help_window.geometry("800x600")

        # 스크롤바가 있는 텍스트 위젯
        frame = ttk.Frame(help_window)
        frame.pack(fill=tk.BOTH, expand=True, padx=10, pady=10)

        scrollbar = ttk.Scrollbar(frame)
        scrollbar.pack(side=tk.RIGHT, fill=tk.Y)

        text_widget = tk.Text(frame, wrap=tk.WORD, yscrollcommand=scrollbar.set,
                             font=("Consolas", 10), padx=10, pady=10)
        text_widget.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        scrollbar.config(command=text_widget.yview)

        # 마크다운 파일 읽기
        try:
            with open(help_file, 'r', encoding='utf-8') as f:
                content = f.read()

            text_widget.insert('1.0', content)
            text_widget.config(state='disabled')  # 읽기 전용

            # 간단한 마크다운 스타일 적용
            text_widget.tag_configure("heading", font=("Consolas", 12, "bold"), foreground="#2E5090")
            text_widget.tag_configure("code", font=("Consolas", 9), background="#F0F0F0")
            text_widget.tag_configure("bold", font=("Consolas", 10, "bold"))

            # 제목 스타일 적용
            text_widget.config(state='normal')
            lines = content.split('\n')
            line_num = 1
            for line in lines:
                if line.startswith('#'):
                    text_widget.tag_add("heading", f"{line_num}.0", f"{line_num}.end")
                elif line.startswith('```'):
                    text_widget.tag_add("code", f"{line_num}.0", f"{line_num}.end")
                elif '**' in line:
                    text_widget.tag_add("bold", f"{line_num}.0", f"{line_num}.end")
                line_num += 1
            text_widget.config(state='disabled')

        except Exception as e:
            messagebox.showerror("오류", f"도움말 파일을 읽을 수 없습니다.\n{str(e)}")
            help_window.destroy()

    def show_about(self):
        """프로그램 정보 표시"""
        about_text = """Flash Asset Manager v1.0

올인원 Flash Asset 업로드 도구

기능:
• C 파일에서 폰트/이미지 자동 인식
• 바이너리 변환
• MCU Flash 업로드
• 통신속도 설정 지원

Developed for DaonTech
"""
        messagebox.showinfo("프로그램 정보", about_text)


# ============================================================================
# 메인
# ============================================================================
if __name__ == "__main__":
    root = tk.Tk()
    app = FlashAssetManager(root)
    root.mainloop()
