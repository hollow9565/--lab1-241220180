# 实验五：活动票务与报名 API 服务

本目录是课程实验五的构建上下文，镜像默认入口监听 `0.0.0.0:8080`，项目标识为
`events`，数据保存在 `/data`（SQLite 文件 `/data/lab5.sqlite3`）。

## 接口

实现 `实验五-公共API约定-v0.1.yaml` 中的全部公共操作：

- 账号：`POST /v1/bootstrap`、`POST /v1/accounts`、`GET /v1/accounts`、
  `POST /v1/auth/login`、`POST /v1/auth/logout`、`GET /v1/me`、
  `PUT /v1/accounts/{accountId}/access`、`GET /v1/ready`
- 业务记录：`POST /v1/item`、`GET /v1/item`（带/不带 `id`）、
  `PATCH /v1/item?id=...`、`DELETE /v1/item?id=...`

业务记录表示“票种”：`value` 是每张票的价格（分），默认活动、场次、票种名和名额
由服务端补齐。项目默认角色为 `participant`，业务管理员为 `admin`。

## 本地运行

```bash
python -m pip install --no-index --find-links=wheels -r requirements.txt
COURSE_BOOTSTRAP_TOKEN=<43-char token> DATA_DIR=/data HOST=0.0.0.0 PORT=8080 \
  python -m app.main
```

服务只使用 Python 3.12 标准库，无需第三方 wheel；`wheels/` 中只有说明文件。

## Docker

```bash
docker build --platform linux/amd64 -t course-api:lab .
docker run -d --name course-lab -p 127.0.0.1:8080:8080 \
  --mount source=course-data,target=/data -e COURSE_BOOTSTRAP_TOKEN course-api:lab
curl -i http://127.0.0.1:8080/v1/ready
```
