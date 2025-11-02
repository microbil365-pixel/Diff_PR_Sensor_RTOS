#!/usr/bin/env python3
"""
Flash Uploader GUI - 외부 Flash 폰트/이미지 업로드 도구
PC에서 MCU로 UART를 통해 폰트/이미지 데이터를 전송
"""

import serial
import serial.tools.list_ports
import struct
import time
import tkinter as tk
from tkinter import ttk, filedialog, messagebox
import threading

# 프로토콜 정의
FLASH_UPLOAD_MAGIC = 0x464C5348  # 'FLSH'
FLASH_UPLOAD_VERSION = 0x0001

# 명령 코드
CMD_PING = 0x01
CMD_GET_INFO = 0x02
CMD_ERASE_PARTITION = 0x03
CMD_WRITE_ASSET = 0x04
CMD_VERIFY_ASSET = 0x05
CMD_LIST_ASSETS = 0x06
CMD_RESET_MCU = 0xFF

# 응답 코드
RESP_OK = 0x00
RESP_ERROR = 0x01
RESP_INVALID_CMD = 0x02
RESP_INVALID_PARAM = 0x03
RESP_FLASH_ERROR = 0x04
RESP_CHECKSUM_ERROR = 0x05
RESP_BUSY = 0x06

# 에셋 타입
ASSET_TYPE_FONT = 0x01
ASSET_TYPE_IMAGE = 0x02


def crc32(data):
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


class FlashUploaderProtocol:
    """Flash 업로더 프로토콜"""

    def __init__(self, serial_port):
        self.ser = serial_port

    def send_packet(self, cmd, data=b''):
        """패킷 전송"""
        # 헤더 생성
        header = struct.pack('<IHBBI',
                            FLASH_UPLOAD_MAGIC,
                            FLASH_UPLOAD_VERSION,
                            cmd,
                            0,  # reserved
                            len(data),
                            crc32(data) if data else 0)

        # 전송
        self.ser.write(header)
        if data:
            self.ser.write(data)

    def receive_response(self, timeout=5.0):
        """응답 수신"""
        start_time = time.time()

        # 헤더 수신 (16 bytes)
        header_data = b''
        while len(header_data) < 16:
            if time.time() - start_time > timeout:
                raise TimeoutError("응답 시간 초과")

            remaining = 16 - len(header_data)
            chunk = self.ser.read(remaining)
            header_data += chunk

        # 헤더 파싱
        magic, version, resp_code, reserved, data_len, checksum = struct.unpack('<IHBBI', header_data)

        if magic != FLASH_UPLOAD_MAGIC:
            raise ValueError(f"잘못된 Magic: 0x{magic:08X}")

        # 데이터 수신
        resp_data = b''
        if data_len > 0:
            while len(resp_data) < data_len:
                if time.time() - start_time > timeout:
                    raise TimeoutError("응답 데이터 시간 초과")

                remaining = data_len - len(resp_data)
                chunk = self.ser.read(remaining)
                resp_data += chunk

            # 체크섬 확인
            if crc32(resp_data) != checksum:
                raise ValueError("체크섬 오류")

        return resp_code, resp_data

    def ping(self):
        """연결 확인"""
        self.send_packet(CMD_PING)
        resp_code, data = self.receive_response()
        return resp_code == RESP_OK

    def get_info(self):
        """Flash 정보 조회"""
        self.send_packet(CMD_GET_INFO)
        resp_code, data = self.receive_response()

        if resp_code != RESP_OK:
            raise Exception(f"정보 조회 실패: {resp_code}")

        # flash_info_t 파싱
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
        """파티션 지우기"""
        data = struct.pack('<B', partition_type)
        self.send_packet(CMD_ERASE_PARTITION, data)
        resp_code, _ = self.receive_response()
        return resp_code == RESP_OK

    def write_asset(self, asset_type, name, asset_data, progress_callback=None):
        """에셋 기록"""
        # flash_write_asset_req_t 생성
        name_bytes = name.encode('utf-8')[:16].ljust(16, b'\x00')
        req_data = struct.pack('<B3x', asset_type)  # type + 3 reserved
        req_data += name_bytes
        req_data += struct.pack('<I', len(asset_data))
        req_data += asset_data

        # 전송
        self.send_packet(CMD_WRITE_ASSET, req_data)

        if progress_callback:
            progress_callback(100)

        resp_code, _ = self.receive_response(timeout=30.0)  # Flash 기록 시간 고려
        return resp_code == RESP_OK

    def verify_asset(self, asset_type, name):
        """에셋 검증"""
        name_bytes = name.encode('utf-8')[:16].ljust(16, b'\x00')
        data = struct.pack('<B', asset_type) + name_bytes
        self.send_packet(CMD_VERIFY_ASSET, data)
        resp_code, _ = self.receive_response()
        return resp_code == RESP_OK

    def list_assets(self, partition_type):
        """에셋 목록"""
        data = struct.pack('<B', partition_type)
        self.send_packet(CMD_LIST_ASSETS, data)
        resp_code, resp_data = self.receive_response()

        if resp_code != RESP_OK:
            return []

        # asset_table_t 파싱 (간단히)
        return resp_data

    def reset_mcu(self):
        """MCU 재시작"""
        self.send_packet(CMD_RESET_MCU)
        # 응답 없음 (MCU가 재시작됨)


class FlashUploaderGUI:
    """Flash 업로더 GUI"""

    def __init__(self, root):
        self.root = root
        self.root.title("Flash Uploader - 외부 Flash 업로드 도구")
        self.root.geometry("800x600")

        self.ser = None
        self.protocol = None

        self.create_widgets()
        self.update_port_list()

    def create_widgets(self):
        """UI 생성"""

        # 상단 프레임 - 연결
        frame_conn = ttk.LabelFrame(self.root, text="연결", padding=10)
        frame_conn.pack(fill=tk.X, padx=10, pady=5)

        ttk.Label(frame_conn, text="포트:").grid(row=0, column=0, sticky=tk.W)
        self.port_combo = ttk.Combobox(frame_conn, width=20, state='readonly')
        self.port_combo.grid(row=0, column=1, padx=5)

        self.btn_refresh = ttk.Button(frame_conn, text="새로고침", command=self.update_port_list)
        self.btn_refresh.grid(row=0, column=2, padx=5)

        self.btn_connect = ttk.Button(frame_conn, text="연결", command=self.connect)
        self.btn_connect.grid(row=0, column=3, padx=5)

        self.lbl_status = ttk.Label(frame_conn, text="연결 안 됨", foreground="red")
        self.lbl_status.grid(row=0, column=4, padx=10)

        # Flash 정보 프레임
        frame_info = ttk.LabelFrame(self.root, text="Flash 정보", padding=10)
        frame_info.pack(fill=tk.X, padx=10, pady=5)

        self.txt_info = tk.Text(frame_info, height=5, state='disabled')
        self.txt_info.pack(fill=tk.X)

        # 업로드 프레임
        frame_upload = ttk.LabelFrame(self.root, text="에셋 업로드", padding=10)
        frame_upload.pack(fill=tk.BOTH, expand=True, padx=10, pady=5)

        ttk.Label(frame_upload, text="파일:").grid(row=0, column=0, sticky=tk.W, pady=5)
        self.txt_file = ttk.Entry(frame_upload, width=50)
        self.txt_file.grid(row=0, column=1, padx=5)
        self.btn_browse = ttk.Button(frame_upload, text="찾아보기", command=self.browse_file)
        self.btn_browse.grid(row=0, column=2, padx=5)

        ttk.Label(frame_upload, text="이름:").grid(row=1, column=0, sticky=tk.W, pady=5)
        self.txt_name = ttk.Entry(frame_upload, width=20)
        self.txt_name.grid(row=1, column=1, sticky=tk.W, padx=5)

        ttk.Label(frame_upload, text="타입:").grid(row=2, column=0, sticky=tk.W, pady=5)
        self.combo_type = ttk.Combobox(frame_upload, width=20, state='readonly')
        self.combo_type['values'] = ('폰트', '이미지')
        self.combo_type.current(0)
        self.combo_type.grid(row=2, column=1, sticky=tk.W, padx=5)

        self.btn_upload = ttk.Button(frame_upload, text="업로드", command=self.upload_asset)
        self.btn_upload.grid(row=3, column=1, sticky=tk.W, padx=5, pady=10)

        self.progress = ttk.Progressbar(frame_upload, mode='determinate')
        self.progress.grid(row=4, column=0, columnspan=3, sticky=tk.EW, padx=5, pady=5)

        # 로그
        ttk.Label(frame_upload, text="로그:").grid(row=5, column=0, sticky=tk.NW, pady=5)
        self.txt_log = tk.Text(frame_upload, height=10, state='disabled')
        self.txt_log.grid(row=6, column=0, columnspan=3, sticky=tk.EW, padx=5)

        # 하단 버튼
        frame_bottom = ttk.Frame(self.root, padding=10)
        frame_bottom.pack(fill=tk.X)

        self.btn_erase = ttk.Button(frame_bottom, text="폰트 파티션 지우기", command=lambda: self.erase_partition(ASSET_TYPE_FONT))
        self.btn_erase.pack(side=tk.LEFT, padx=5)

        self.btn_get_info = ttk.Button(frame_bottom, text="정보 조회", command=self.get_flash_info)
        self.btn_get_info.pack(side=tk.LEFT, padx=5)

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

    def connect(self):
        """연결"""
        if self.ser and self.ser.is_open:
            # 연결 해제
            self.ser.close()
            self.ser = None
            self.protocol = None
            self.lbl_status.config(text="연결 안 됨", foreground="red")
            self.btn_connect.config(text="연결")
            self.log("연결 해제")
            return

        port = self.port_combo.get()
        if not port:
            messagebox.showerror("오류", "포트를 선택하세요")
            return

        try:
            self.ser = serial.Serial(port, 115200, timeout=1)
            self.protocol = FlashUploaderProtocol(self.ser)

            # PING 테스트
            if self.protocol.ping():
                self.lbl_status.config(text="연결됨", foreground="green")
                self.btn_connect.config(text="연결 해제")
                self.log(f"연결 성공: {port}")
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
            messagebox.showerror("오류", "먼저 연결하세요")
            return

        try:
            info = self.protocol.get_info()

            text = f"Flash 크기: {info['flash_size'] / 1024 / 1024:.1f} MB\n"
            text += f"Flash ID: 0x{info['flash_id']:06X}\n"
            text += f"폰트: {info['font_count']}개 (여유: {info['font_free'] / 1024:.1f} KB)\n"
            text += f"이미지: {info['image_count']}개 (여유: {info['image_free'] / 1024:.1f} KB)\n"

            self.txt_info.config(state='normal')
            self.txt_info.delete('1.0', tk.END)
            self.txt_info.insert('1.0', text)
            self.txt_info.config(state='disabled')

            self.log("Flash 정보 조회 완료")

        except Exception as e:
            messagebox.showerror("오류", str(e))
            self.log(f"정보 조회 실패: {e}")

    def browse_file(self):
        """파일 찾아보기"""
        filename = filedialog.askopenfilename(
            title="에셋 파일 선택",
            filetypes=[("Binary files", "*.bin"), ("All files", "*.*")]
        )
        if filename:
            self.txt_file.delete(0, tk.END)
            self.txt_file.insert(0, filename)

    def upload_asset(self):
        """에셋 업로드"""
        if not self.protocol:
            messagebox.showerror("오류", "먼저 연결하세요")
            return

        filename = self.txt_file.get()
        name = self.txt_name.get()
        asset_type = ASSET_TYPE_FONT if self.combo_type.current() == 0 else ASSET_TYPE_IMAGE

        if not filename or not name:
            messagebox.showerror("오류", "파일과 이름을 입력하세요")
            return

        try:
            # 파일 읽기
            with open(filename, 'rb') as f:
                data = f.read()

            self.log(f"업로드 시작: {name} ({len(data)} bytes)")

            # 업로드
            def progress_callback(percent):
                self.progress['value'] = percent
                self.root.update()

            if self.protocol.write_asset(asset_type, name, data, progress_callback):
                # 검증
                if self.protocol.verify_asset(asset_type, name):
                    messagebox.showinfo("성공", "업로드 및 검증 완료!")
                    self.log(f"업로드 성공: {name}")
                    self.get_flash_info()
                else:
                    messagebox.showerror("오류", "검증 실패")
                    self.log(f"검증 실패: {name}")
            else:
                messagebox.showerror("오류", "업로드 실패")
                self.log(f"업로드 실패: {name}")

        except Exception as e:
            messagebox.showerror("오류", str(e))
            self.log(f"업로드 오류: {e}")

        finally:
            self.progress['value'] = 0

    def erase_partition(self, partition_type):
        """파티션 지우기"""
        if not self.protocol:
            messagebox.showerror("오류", "먼저 연결하세요")
            return

        type_name = "폰트" if partition_type == ASSET_TYPE_FONT else "이미지"

        if not messagebox.askyesno("확인", f"{type_name} 파티션을 지우시겠습니까?"):
            return

        try:
            if self.protocol.erase_partition(partition_type):
                messagebox.showinfo("성공", f"{type_name} 파티션 지우기 완료")
                self.log(f"{type_name} 파티션 지우기 완료")
                self.get_flash_info()
            else:
                messagebox.showerror("오류", "파티션 지우기 실패")
                self.log(f"{type_name} 파티션 지우기 실패")

        except Exception as e:
            messagebox.showerror("오류", str(e))
            self.log(f"파티션 지우기 오류: {e}")


if __name__ == "__main__":
    root = tk.Tk()
    app = FlashUploaderGUI(root)
    root.mainloop()
