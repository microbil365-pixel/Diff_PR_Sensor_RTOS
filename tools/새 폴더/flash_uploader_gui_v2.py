#!/usr/bin/env python3
"""
Flash Uploader GUI v2 - 개선된 업로더
- partition_map.json 지원
- 일괄 업로드
- 파티션 정보 표시
"""

import serial
import serial.tools.list_ports
import struct
import time
import json
import os
import tkinter as tk
from tkinter import ttk, filedialog, messagebox
from flash_uploader_gui import FlashUploaderProtocol, crc32, ASSET_TYPE_FONT, ASSET_TYPE_IMAGE


class FlashUploaderGUI_V2:
    """개선된 Flash 업로더 GUI"""

    def __init__(self, root):
        self.root = root
        self.root.title("Flash Uploader v2 - 다중 에셋 업로드")
        self.root.geometry("900x700")

        self.ser = None
        self.protocol = None
        self.package_dir = None
        self.partition_map = None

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

        self.txt_info = tk.Text(frame_info, height=4, state='disabled')
        self.txt_info.pack(fill=tk.X)

        # 패키지 선택 프레임
        frame_package = ttk.LabelFrame(self.root, text="패키지 선택", padding=10)
        frame_package.pack(fill=tk.X, padx=10, pady=5)

        ttk.Label(frame_package, text="폴더:").grid(row=0, column=0, sticky=tk.W)
        self.txt_package = ttk.Entry(frame_package, width=60)
        self.txt_package.grid(row=0, column=1, padx=5)
        self.btn_browse_pkg = ttk.Button(frame_package, text="찾아보기", command=self.browse_package)
        self.btn_browse_pkg.grid(row=0, column=2, padx=5)

        self.btn_load_pkg = ttk.Button(frame_package, text="패키지 로드", command=self.load_package)
        self.btn_load_pkg.grid(row=1, column=1, sticky=tk.W, pady=5)

        # 에셋 목록 프레임
        frame_assets = ttk.LabelFrame(self.root, text="에셋 목록", padding=10)
        frame_assets.pack(fill=tk.BOTH, expand=True, padx=10, pady=5)

        # 트리뷰 (체크박스 포함)
        columns = ('이름', '타입', '크기', '상태')
        self.tree = ttk.Treeview(frame_assets, columns=columns, show='tree headings', height=10)

        self.tree.column('#0', width=50)
        self.tree.heading('#0', text='선택')

        for col in columns:
            self.tree.heading(col, text=col)
            if col == '이름':
                self.tree.column(col, width=200)
            elif col == '타입':
                self.tree.column(col, width=100)
            elif col == '크기':
                self.tree.column(col, width=120)
            else:
                self.tree.column(col, width=120)

        self.tree.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)

        scrollbar = ttk.Scrollbar(frame_assets, orient=tk.VERTICAL, command=self.tree.yview)
        scrollbar.pack(side=tk.RIGHT, fill=tk.Y)
        self.tree.configure(yscrollcommand=scrollbar.set)

        # 체크박스 토글
        self.tree.bind('<Button-1>', self.toggle_check)

        # 업로드 프레임
        frame_upload = ttk.Frame(self.root, padding=10)
        frame_upload.pack(fill=tk.X)

        self.btn_upload_all = ttk.Button(frame_upload, text="선택 항목 업로드", command=self.upload_selected)
        self.btn_upload_all.pack(side=tk.LEFT, padx=5)

        self.btn_verify_all = ttk.Button(frame_upload, text="전체 검증", command=self.verify_all)
        self.btn_verify_all.pack(side=tk.LEFT, padx=5)

        self.btn_erase_font = ttk.Button(frame_upload, text="폰트 파티션 지우기",
                                         command=lambda: self.erase_partition(ASSET_TYPE_FONT))
        self.btn_erase_font.pack(side=tk.LEFT, padx=5)

        self.progress = ttk.Progressbar(frame_upload, mode='determinate')
        self.progress.pack(side=tk.LEFT, fill=tk.X, expand=True, padx=10)

        # 로그 프레임
        frame_log = ttk.LabelFrame(self.root, text="로그", padding=10)
        frame_log.pack(fill=tk.BOTH, expand=True, padx=10, pady=5)

        self.txt_log = tk.Text(frame_log, height=8, state='disabled')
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
            return

        try:
            info = self.protocol.get_info()

            text = f"Flash 크기: {info['flash_size'] / 1024 / 1024:.1f} MB  |  "
            text += f"Flash ID: 0x{info['flash_id']:06X}\n"
            text += f"폰트: {info['font_count']}개 (여유: {info['font_free'] / 1024:.1f} KB)  |  "
            text += f"이미지: {info['image_count']}개 (여유: {info['image_free'] / 1024:.1f} KB)"

            self.txt_info.config(state='normal')
            self.txt_info.delete('1.0', tk.END)
            self.txt_info.insert('1.0', text)
            self.txt_info.config(state='disabled')

        except Exception as e:
            self.log(f"정보 조회 실패: {e}")

    def browse_package(self):
        """패키지 폴더 선택"""
        folder = filedialog.askdirectory(title="패키지 폴더 선택")
        if folder:
            self.txt_package.delete(0, tk.END)
            self.txt_package.insert(0, folder)

    def load_package(self):
        """패키지 로드"""
        self.package_dir = self.txt_package.get()
        if not self.package_dir or not os.path.isdir(self.package_dir):
            messagebox.showerror("오류", "유효한 폴더를 선택하세요")
            return

        # partition_map.json 읽기
        map_file = os.path.join(self.package_dir, 'partition_map.json')
        if not os.path.exists(map_file):
            messagebox.showerror("오류", "partition_map.json을 찾을 수 없습니다")
            return

        try:
            with open(map_file, 'r', encoding='utf-8') as f:
                self.partition_map = json.load(f)

            # 트리뷰 초기화
            for item in self.tree.get_children():
                self.tree.delete(item)

            # 폰트 추가
            for font in self.partition_map.get('fonts', []):
                self.tree.insert('', tk.END, text='☑',
                                values=(font['name'], '폰트',
                                       f"{font['size'] / 1024:.1f} KB", '대기'),
                                tags=('checked', 'font', font['name']))

            # 이미지 추가
            for image in self.partition_map.get('images', []):
                self.tree.insert('', tk.END, text='☑',
                                values=(image['name'], '이미지',
                                       f"{image['size'] / 1024:.1f} KB", '대기'),
                                tags=('checked', 'image', image['name']))

            self.log(f"패키지 로드: {len(self.partition_map.get('fonts', []))}개 폰트, "
                    f"{len(self.partition_map.get('images', []))}개 이미지")

        except Exception as e:
            messagebox.showerror("오류", f"패키지 로드 실패: {e}")
            self.log(f"패키지 로드 실패: {e}")

    def toggle_check(self, event):
        """체크박스 토글"""
        item = self.tree.identify('item', event.x, event.y)
        if item:
            tags = self.tree.item(item, 'tags')
            if 'checked' in tags:
                self.tree.item(item, text='☐', tags=[t for t in tags if t != 'checked'])
            else:
                self.tree.item(item, text='☑', tags=tags + ('checked',))

    def upload_selected(self):
        """선택 항목 업로드"""
        if not self.protocol:
            messagebox.showerror("오류", "먼저 연결하세요")
            return

        if not self.partition_map:
            messagebox.showerror("오류", "먼저 패키지를 로드하세요")
            return

        # 선택된 항목 수집
        selected_items = []
        for item in self.tree.get_children():
            tags = self.tree.item(item, 'tags')
            if 'checked' in tags:
                selected_items.append(item)

        if not selected_items:
            messagebox.showwarning("경고", "업로드할 항목을 선택하세요")
            return

        # 업로드 진행
        total = len(selected_items)
        success = 0

        for idx, item in enumerate(selected_items):
            tags = self.tree.item(item, 'tags')
            asset_name = [t for t in tags if t not in ('checked', 'font', 'image')][0]
            asset_type = ASSET_TYPE_FONT if 'font' in tags else ASSET_TYPE_IMAGE

            # 진행률 업데이트
            self.progress['value'] = (idx / total) * 100
            self.root.update()

            # 상태 업데이트
            self.tree.set(item, '상태', '업로드 중...')
            self.root.update()

            # 파일 읽기
            asset_info = None
            if asset_type == ASSET_TYPE_FONT:
                asset_info = next((f for f in self.partition_map['fonts'] if f['name'] == asset_name), None)
            else:
                asset_info = next((i for i in self.partition_map['images'] if i['name'] == asset_name), None)

            if not asset_info:
                self.tree.set(item, '상태', '❌ 정보 없음')
                continue

            file_path = os.path.join(self.package_dir, asset_info['file'])
            if not os.path.exists(file_path):
                self.tree.set(item, '상태', '❌ 파일 없음')
                self.log(f"파일 없음: {file_path}")
                continue

            try:
                with open(file_path, 'rb') as f:
                    data = f.read()

                # 업로드
                if self.protocol.write_asset(asset_type, asset_name, data):
                    # 검증
                    if self.protocol.verify_asset(asset_type, asset_name):
                        self.tree.set(item, '상태', '✓ 완료')
                        success += 1
                        self.log(f"✓ {asset_name} 업로드 성공")
                    else:
                        self.tree.set(item, '상태', '❌ 검증 실패')
                        self.log(f"✗ {asset_name} 검증 실패")
                else:
                    self.tree.set(item, '상태', '❌ 업로드 실패')
                    self.log(f"✗ {asset_name} 업로드 실패")

            except Exception as e:
                self.tree.set(item, '상태', f'❌ {str(e)[:10]}')
                self.log(f"✗ {asset_name} 오류: {e}")

        self.progress['value'] = 100
        messagebox.showinfo("완료", f"{success}/{total}개 업로드 완료")
        self.log(f"=== 업로드 완료: {success}/{total} ===")
        self.get_flash_info()

    def verify_all(self):
        """전체 검증"""
        if not self.protocol or not self.partition_map:
            return

        success = 0
        total = 0

        for font in self.partition_map.get('fonts', []):
            total += 1
            if self.protocol.verify_asset(ASSET_TYPE_FONT, font['name']):
                success += 1
                self.log(f"✓ {font['name']} 검증 성공")
            else:
                self.log(f"✗ {font['name']} 검증 실패")

        for image in self.partition_map.get('images', []):
            total += 1
            if self.protocol.verify_asset(ASSET_TYPE_IMAGE, image['name']):
                success += 1
                self.log(f"✓ {image['name']} 검증 성공")
            else:
                self.log(f"✗ {image['name']} 검증 실패")

        messagebox.showinfo("검증 완료", f"{success}/{total}개 검증 성공")

    def erase_partition(self, partition_type):
        """파티션 지우기"""
        if not self.protocol:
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

        except Exception as e:
            messagebox.showerror("오류", str(e))
            self.log(f"파티션 지우기 오류: {e}")


if __name__ == "__main__":
    root = tk.Tk()
    app = FlashUploaderGUI_V2(root)
    root.mainloop()
