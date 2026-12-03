# msPTI安装指南

<br>

## 1. 安装说明

本工具已集成于CANN中，若已安装CANN且无需更新此工具，可直接使用，无需按本文档安装。

若您的环境尚未安装CANN，请参见《[CANN 快速安装](https://www.hiascend.com/zh/cann/download)》安装昇腾NPU驱动和CANN软件（包含Toolkit和ops包），并配置环境变量。

如需单独升级本工具或使用最新版本，您可通过以下三种方式进行安装：[在线安装](#21-在线安装)、[离线安装](#22-离线安装)、[源码安装](#23-源码安装)。

## 2. 安装方式

### 2.1 在线安装

若您的设备具备互联网访问能力，可通过一条命令自动完成工具的下载与安装。请参见昇腾社区MindStudio[下载](https://www.hiascend.com/zh/developer/software/mindstudio/download)页面，选择对应的CANN版本，并在安装方式中选择“在线安装”，系统将引导您完成后续操作。

### 2.2 离线安装

对处于企业内网等无外网环境的设备，请先在可联网的机器上下载完整的离线安装包，再将其传输至目标设备进行安装。请参见昇腾社区MindStudio[下载](https://www.hiascend.com/zh/developer/software/mindstudio/download)页面，选择对应的CANN版本，并在安装方式中选择“离线安装”，获取对应的安装包及操作指引。

### 2.3 源码安装

如需使用最新代码的功能，或对源码进行修改以增强功能，可下载本仓库代码，自行编译、打包工具并完成安装。

#### 2.3.1 环境准备

源码编译统一使用MindStudio标准构建环境。

- 日常开发或使用已发布镜像，请参考《[MindStudio工具开发环境安装指导](https://gitcode.com/Ascend/msot/blob/master/docs/zh/common/dev_env_setup.md)》。
- 需要从基础操作系统复现环境、执行源码构建验证或单元测试验证时，必须参考《[MindStudio统一构建镜像制作指南](https://gitcode.com/Ascend/msot/blob/master/docs/zh/common/docker_image_build_guide.md)》，从openEuler基础镜像现场构建环境镜像。

本文档后续的源码编译和单元测试命令，均在上述指定镜像容器或现场构建的环境镜像的容器中执行，CANN软件包版本、GCC版本和Python版本以统一镜像制作指南为准，本仓库不重复维护。

镜像构建完成后，必须使用统一镜像制作指南第7章给出的 `ctr_in.py` 命令，在交互式终端中启动并进入容器。不得使用普通 `docker run` 创建容器，也不得使用 `docker exec <容器名> bash -c '<命令>'` 替代交互式环境；否则可能跳过 Python、GCC和CANN环境初始化。

进入 `ctr_in.py` 打开的交互式容器Shell后，执行如下命令克隆本仓库：

```bash
cd ~
git clone https://gitcode.com/Ascend/mspti.git -b master
```

#### 2.3.2 执行编译

保持在 `ctr_in.py` 打开的同一个交互式容器Shell中，在仓库根目录执行以下命令，自动完成依赖下载与构建：

```bash
cd ~/mspti
python3 build.py
```

构建成功后，安装包将生成在 `artifacts/` 目录下。

#### 2.3.3 执行单元测试（可选）

此步骤非安装必需。如需验证代码基本功能，可执行单元测试：

```bash
cd ~/mspti
python3 build.py test
```

命令返回码为0，且测试用例均无失败，表示单元测试通过。

#### 2.3.4 安装

##### 2.3.4.1 安装包

将run包拷贝到运行环境中（本机安装无需拷贝），执行如下安装操作：

```bash
chmod +x mindstudio-profiler-tools-interface_{version}_{arch}.run
./mindstudio-profiler-tools-interface_{version}_{arch}.run --install
```

安装命令支持`--install-path=<path>`等参数，具体使用方式请参见[参数说明](#61-参数说明)。

如果安装前已使能CANN环境变量（例如以CANN运行用户执行`source ${install_path}/set_env.sh`，其中`${install_path}`为CANN安装路径，例如`/usr/local/Ascend/cann`），安装脚本会自动识别`ASCEND_HOME_PATH`环境变量指向的有效CANN安装目录，并将msPTI安装到该目录下；未使能该环境变量或该目录不是有效的CANN安装目录时，则安装到[默认路径](#61-参数说明)。

执行安装命令时，会自动执行--check检查，校验软件包的一致性和完整性，出现如下回显信息，表示软件包校验成功。

```text
Verifying archive integrity...  100%   SHA256 checksums are OK. All good.
```

安装完成后，若显示如下信息，则说明软件安装成功：

```text
MindStudio-Profiler-Tools-Interface package install success.
```

## 3. 验证安装

安装完成后，执行以下命令验证工具是否安装成功：

```bash
python3 -c "import mspti; print('All is OK')"
```

若输出不报错，且能显示'All is OK'，则表明安装成功。

若提示模块不存在，请确认当前终端使用的是安装 `msPTI` 的Python环境。

## 4. 卸载

可通过如下步骤卸载：

1. 下载脚本。

   ```bash
   curl -O https://inst.obs.cn-north-4.myhuaweicloud.com/26.1.0/ms_install.py
   ```

   > [!NOTE]
   >
   > - 需要联网环境才能下载，若环境不允许联网或处于离线状态，请先在可联网的环境下载该脚本后拷贝到目标设备。
   > - 若执行命令无响应或出现连接失败、SSL证书错误等问题，请参见[FAQ](https://www.hiascend.com/developer/blog/details/02176213671719317003)。

2. 执行卸载。

   ```bash
   python3 ms_install.py uninstall {tools_name}
   ```

   其中{tools_name}配置为需卸载的工具名称，可通过`python3 ms_install.py help`命令查询，在打印信息中的Available Tools字段下显示工具名称。

   卸载成功打印如下信息：

   ```text
   Successfully uninstalled 1 tool ({tools_name})
   ```

## 5. 升级

升级即“先卸后装”。直接执行安装命令，工具将自动卸载旧版本，并引导您完成覆盖安装。

可通过`pip show mspti`命令查看当前环境的版本信息，再选择需要升级的版本。升级版本时需要关注版本配套关系，请参见《[版本说明](https://gitcode.com/Ascend/release-management/blob/master/MindStudio/master/release_notes.md)》。

## 6. 附录

### 6.1 参数说明

msPTI工具run包的安装命令可配置如下参数：

| 参数     | 可选/必选 | 说明                                                                                                                                                                               |
| --------| -------  |----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| --install | 可选 | 安装软件包。可配置--install-path参数指定软件的安装路径；不配置--install-path参数时，则直接安装到默认路径下。                                                                                                             |
| --uninstall | 可选 | 卸载软件包。可配置--install-path参数指定软件安装时的路径；不配置--install-path参数时，则直接卸载默认路径下的msPTI（已使能CANN环境变量时，默认路径为ASCEND_HOME_PATH指向的CANN目录）。|
| --install-path | 可选 | 安装路径，必须指定到CANN层目录，比如/usr/local/Ascend/cann-9.0.0。如果用户未指定安装路径，则优先使用环境变量ASCEND_HOME_PATH指向的CANN目录（已使能CANN环境变量时）；未设置该环境变量时，软件会安装到默认路径下，默认安装路径如下：<br>&#8226; root用户：“/usr/local/Ascend/cann”。<br>&#8226; 非root用户：“${HOME}/Ascend/cann”，${HOME}为当前用户的家目录。 |
| --install-for-all | 可选 | 安装时，允许其他用户具有安装用户组的权限。当安装携带该参数时，支持其他用户使用msPTI运行业务，但该参数存在安全风险，请谨慎使用。                                                                                                               |

安装run包还可指定其他参数，具体可通过./xxx.run --help命令查看。
