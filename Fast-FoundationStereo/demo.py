import numpy as np
import struct


def convert_ply_m_to_mm(input_path: str, output_path: str):
    """
    将PLY点云文件从米(m)转换为毫米(mm)
    坐标值乘以1000
    """
    with open(input_path, 'rb') as f:
        # 读取头部
        header_lines = []
        while True:
            line = f.readline().decode('ascii').strip()
            header_lines.append(line)
            if line == 'end_header':
                break
        
        # 解析头部信息
        vertex_count = 0
        properties = []
        for line in header_lines:
            if line.startswith('element vertex '):
                vertex_count = int(line.split()[-1])
            elif line.startswith('property '):
                parts = line.split()
                prop_type = parts[1]
                prop_name = parts[2]
                properties.append((prop_type, prop_name))
        
        # 计算每个顶点的字节数
        type_sizes = {
            'char': 1, 'uchar': 1,
            'short': 2, 'ushort': 2,
            'int': 4, 'uint': 4,
            'float': 4, 'double': 8
        }
        vertex_size = sum(type_sizes[t] for t, _ in properties)
        
        # 读取所有顶点数据
        data = f.read()
    
    # 解析并转换坐标
    x_idx = next(i for i, (_, name) in enumerate(properties) if name == 'x')
    y_idx = next(i for i, (_, name) in enumerate(properties) if name == 'y')
    z_idx = next(i for i, (_, name) in enumerate(properties) if name == 'z')
    
    # 构建格式字符串
    format_str = ''
    for t, _ in properties:
        if t == 'char': format_str += 'b'
        elif t == 'uchar': format_str += 'B'
        elif t == 'short': format_str += 'h'
        elif t == 'ushort': format_str += 'H'
        elif t == 'int': format_str += 'i'
        elif t == 'uint': format_str += 'I'
        elif t == 'float': format_str += 'f'
        elif t == 'double': format_str += 'd'
    
    # 解包所有顶点
    vertices = []
    offset = 0
    for _ in range(vertex_count):
        vertex = struct.unpack_from('<' + format_str, data, offset)
        # 转换坐标 (米 -> 毫米)
        vertex_list = list(vertex)
        vertex_list[x_idx] *= 1000
        vertex_list[y_idx] *= 1000
        vertex_list[z_idx] *= 1000
        vertices.append(tuple(vertex_list))
        offset += vertex_size
    
    # 写回文件
    with open(output_path, 'wb') as f:
        # 写入头部
        for line in header_lines:
            f.write((line + '\n').encode('ascii'))
        
        # 写入顶点数据
        for vertex in vertices:
            f.write(struct.pack('<' + format_str, *vertex))
    
    print(f"转换完成: {input_path} -> {output_path}")
    print(f"顶点数: {vertex_count}")


if __name__ == "__main__":
    input_file = r"D:\CodeSpace\workspace_ai\Images2PointCloud\Fast-FoundationStereo\output\cloud_denoise.ply"
    output_file = r"D:\CodeSpace\workspace_ai\Images2PointCloud\Fast-FoundationStereo\output\cloud_denoise_mm.ply"
    
    convert_ply_m_to_mm(input_file, output_file)
