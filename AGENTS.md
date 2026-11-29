# RM-EC 开发约定

- 修改 Platform、BSP、Components 或开展板端验证前，先阅读项目技能 [`rmec-development`](.agents/skills/rmec-development/SKILL.md)。
- 涉及 Flash 备份、写入门禁、恢复或读回异常时，同时阅读 [`rmec-flash-readback`](.agents/skills/rmec-flash-readback/SKILL.md)。
- 阶段任务决定本轮允许的实板操作范围。保留已有工作区改动，修改限于当前任务并用对应证据验证。
- 禁止破坏性 Git 操作。提交或推送须有用户明确授权。
- 接收或分发工作包时，读取 [项目台账](docs/development/project-status.md)、[工作流规范](docs/development/collaboration.md)和[任务模板](docs/development/work-package-template.md)。使用已有子系统工作流，按项目规范交付远端分支、PR、CI 和验证记录。
